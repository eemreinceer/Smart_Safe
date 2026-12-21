const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');

// The emulator accepts unsigned fixture tokens. Keep all writes on loopback.
const base = 'http://127.0.0.1:19011';
const project = 'demo-smartsafe-' + Date.now();
const base64 = value => Buffer.from(JSON.stringify(value)).toString('base64url');
function token(uid, claims) {
    const iat = Math.floor(Date.now() / 1000);
    const payload = {
        iss: `https://securetoken.google.com/${project}`, aud: project,
        iat, exp: iat + 3600, auth_time: iat, user_id: uid, sub: uid,
        firebase: { sign_in_provider: 'custom' }, ...claims
    };
    return `${base64({ alg: 'none', typ: 'JWT' })}.${base64(payload)}.`;
}

function request(path, auth, { method = 'GET', data, headers } = {}) {
    const query = new URLSearchParams({ ns: project });
    if (auth && auth !== 'owner') query.set('auth', auth);
    const authorization = auth === 'owner' ? { Authorization: 'Bearer owner' } : {};
    return fetch(`${base}${path}.json?${query}`, {
        method, headers: { 'Content-Type': 'application/json', ...authorization, ...headers },
        body: data === undefined ? undefined : JSON.stringify(data)
    });
}

async function run() {
    const rules = JSON.parse(readFileSync(join(__dirname, '../database.rules.json'), 'utf8'));
    const loaded = await request('/.settings/rules', 'owner', { method: 'PUT', data: rules });
    assert.equal(loaded.status, 200, await loaded.text());

    const admin = token('admin-test', { admin: true });
    const operator = token('operator-test', { operator: true });
    const device = token('device-test', { device_id: 'safe_001' });
    const other = token('another-device', { device_id: 'other' });
    const status = '/safe_001/status';
    const nowValue = { '.sv': 'timestamp' };
    assert.equal((await request(status, device, { method: 'PATCH', data: {
        is_online: true, is_locked: true, last_seen: 0, heartbeat_ms: nowValue, state: 'LOCKDOWN'
    } })).status, 200);
    assert.equal((await request(status, device, { method: 'PATCH', data: {
        is_online: true, is_locked: true, last_seen: 0, unexpected_field: 'x'
    } })).status, 401, 'status rejects unexpected extra fields');
    assert.equal((await request(status, device, { method: 'PATCH', data: {
        is_online: true, is_locked: true, last_seen: 0, heartbeat_ms: 1234567890123
    } })).status, 401, 'status heartbeat_ms must be server timestamp');
    const heartbeat = await (await request(status, operator)).json();
    assert.equal(heartbeat.last_seen, 0);
    assert.ok(Math.abs(Date.now() - heartbeat.heartbeat_ms) < 5000);
    const log = await request('/safe_001/logs', device, { method: 'POST', data: {
        event: 'UNAUTHORIZED', method: 'UNKNOWN', timestamp: 0, received_at: nowValue
    } });
    assert.equal(log.status, 200);
    assert.equal((await request('/safe_001/logs', device, { method: 'POST', data: {
        event: 'UNAUTHORIZED', method: 'UNKNOWN', timestamp: 0, received_at: nowValue, extra: 1
    } })).status, 401, 'logs reject unexpected extra fields');
    assert.equal((await request('/safe_001/logs', device, { method: 'POST', data: {
        event: 'UNAUTHORIZED', method: 'UNKNOWN', timestamp: 0, received_at: Date.now()
    } })).status, 401, 'logs received_at must be server timestamp');
    assert.equal((await request('/safe_001/logs', device, { method: 'POST', data: {
        event: 'UNAUTHORIZED', method: 'UNKNOWN', timestamp: 0, received_at: nowValue,
        photo_base64: 'data:image/jpeg;base64,' + 'A'.repeat(150000)
    } })).status, 401, 'logs reject oversized photo_base64');
    const logKey = (await log.json()).name;
    const incident = await (await request(`/safe_001/logs/${logKey}`, operator)).json();
    assert.equal(incident.timestamp, 0, 'receiving an event must not invent the occurrence time');
    assert.ok(Math.abs(Date.now() - incident.received_at) < 5000);
    const path = '/safe_001/control/unlock';
    const put = (auth, data, headers) => request(path, auth, { method: 'PUT', data, headers });
    const deny = async promise => assert.equal((await promise).status, 401);
    await deny(put(null, Date.now()));
    await deny(put(operator, Date.now()));
    await deny(put(device, Date.now()));
    await deny(put(other, Date.now()));
    await deny(put(token('false-admin', { admin: false }), Date.now()));
    await deny(put(token('string-admin', { admin: 'true' }), Date.now()));
    await deny(put(admin, String(Date.now())));
    await deny(put(admin, -Date.now()));
    await deny(put(admin, Date.now() - 6000));
    await deny(put(admin, Date.now() + 5000));
    await deny(put(admin, Date.now() + 0.5));
    await deny(request(path, other));
    await deny(request(path, operator));
    await deny(request(path, admin));

    const issuedAt = Date.now();
    assert.equal((await put(admin, issuedAt)).status, 200);
    await deny(put(admin, Date.now()));
    const command = await request(path, device, { headers: { 'X-Firebase-ETag': 'true' } });
    assert.equal(await command.json(), issuedAt);
    const etag = command.headers.get('etag');
    assert.ok(etag);
    await deny(put(other, -issuedAt, { 'If-Match': etag }));

    const simultaneous = await Promise.all([
        put(device, -issuedAt, { 'If-Match': etag }),
        put(device, -issuedAt, { 'If-Match': etag })
    ]);
    assert.equal(simultaneous.filter(response => response.ok).length, 1);
    await deny(put(admin, issuedAt));
    await deny(put(admin, issuedAt - 1));
    assert.equal((await put(admin, Date.now())).status, 200);

    // A previously accepted request remains claimable after the issuance window.
    const stillFresh = Date.now() - 10000;
    assert.equal((await put('owner', stillFresh)).status, 200);
    const freshRead = await request(path, device, { headers: { 'X-Firebase-ETag': 'true' } });
    assert.ok(freshRead.headers.get('etag'));
    assert.equal((await put(device, -stillFresh, { 'If-Match': freshRead.headers.get('etag') })).status, 200);

    const expired = Date.now() - 16000;
    assert.equal((await put('owner', expired)).status, 200);
    await deny(put(device, -expired));
    assert.equal((await put(admin, Date.now())).status, 200);

    // Alarm and diag channels use the same integer timestamp + ETag claim protection.
    for (const controlPath of ['/safe_001/control/alarm', '/safe_001/control/diag']) {
        const cPut = (auth, data, headers) => request(controlPath, auth, { method: 'PUT', data, headers });
        await deny(cPut(operator, Date.now()));
        await deny(cPut(device, Date.now()));
        await deny(cPut(admin, 'TRIGGER'));
        await deny(cPut(admin, Date.now() - 6000));
        await deny(cPut(admin, Date.now() + 0.5));
        const ts = Date.now();
        assert.equal((await cPut(admin, ts)).status, 200, controlPath + ' accepts fresh admin request');
        await deny(cPut(admin, Date.now()));
        const readCmd = await request(controlPath, device, { headers: { 'X-Firebase-ETag': 'true' } });
        assert.equal(await readCmd.json(), ts);
        const cmdEtag = readCmd.headers.get('etag');
        assert.ok(cmdEtag);
        assert.equal((await cPut(device, -ts, { 'If-Match': cmdEtag })).status, 200, controlPath + ' device claim');
        await deny(cPut(admin, ts));
        await deny(cPut(device, -ts));

        if (controlPath === '/safe_001/control/diag') {
            const diagPath = '/safe_001/diag/log';
            const diagPayload = { requestId: ts, at: nowValue, text: '[SYS] Heap: 120000\n' };
            assert.equal((await request(diagPath, admin, { method: 'PUT', data: diagPayload })).status, 401, 'admin cannot forge diag log');
            assert.equal((await request(diagPath, device, { method: 'PUT', data: { ...diagPayload, extra: 1 } })).status, 401, 'diag rejects extra fields');
            assert.equal((await request(diagPath, device, { method: 'PUT', data: { ...diagPayload, text: 'A'.repeat(4097) } })).status, 401, 'diag rejects oversize text');
            assert.equal((await request(diagPath, device, { method: 'PUT', data: diagPayload })).status, 200, 'device writes diag snapshot');
            assert.equal((await request(diagPath, operator)).status, 401, 'operator cannot read diag log');
            assert.equal((await request(diagPath, admin)).status, 200, 'admin reads diag log');
            assert.equal((await request(diagPath, admin, { method: 'DELETE' })).status, 200, 'admin clears diag log');
        }
    }

    // OTA mode is an admin-only boolean toggle (no timeout); device can only clear it to false.
    const otaPath = '/safe_001/control/ota';
    await deny(request(otaPath, operator));
    await deny(request(otaPath, operator, { method: 'PUT', data: true }));
    await deny(request(otaPath, device, { method: 'PUT', data: true }));
    await deny(request(otaPath, admin, { method: 'PUT', data: Date.now() }));
    assert.equal((await request(otaPath, admin, { method: 'PUT', data: true })).status, 200);
    assert.equal(await (await request(otaPath, device)).json(), true);
    assert.equal(await (await request(otaPath, admin)).json(), true);
    assert.equal((await request(otaPath, device, { method: 'PUT', data: false })).status, 200);
    assert.equal(await (await request(otaPath, device)).json(), false);
    assert.equal((await request(otaPath, admin, { method: 'PUT', data: true })).status, 200);
    assert.equal((await request(otaPath, admin, { method: 'PUT', data: false })).status, 200);

    console.log('PASS: role separation, server heartbeat, schema caps, alarm, ota toggle & diag claims, replay rejection, expiry');
}

run().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
