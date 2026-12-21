const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');

// Emulator-only test for admin-managed authorized cards and the learn handshake.
const base = 'http://127.0.0.1:19011';
const project = 'demo-smartsafe-cards-' + Date.now();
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

function request(path, auth, { method = 'GET', data } = {}) {
    const query = new URLSearchParams({ ns: project });
    if (auth && auth !== 'owner') query.set('auth', auth);
    const authorization = auth === 'owner' ? { Authorization: 'Bearer owner' } : {};
    return fetch(`${base}${path}.json?${query}`, {
        method, headers: { 'Content-Type': 'application/json', ...authorization },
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
    const put = (path, auth, data) => request(path, auth, { method: 'PUT', data });
    const status = async promise => (await promise).status;
    const card = uid => `/safe_001/cards/${uid}`;

    const add = (uid, name, slot, user = admin) => request('/safe_001', user, {
        method: 'PATCH', data: { ['cards/' + uid]: name, ['cardSlots/s' + slot]: uid }
    });
    // Cards: only admin writes; admin/operator/device read.
    assert.equal(await status(add('058215EB39B200', 'Ayse', 0)), 200);
    assert.equal(await status(put(card('A1B2C3D4'), operator, 'Mehmet')), 401, 'operator cannot add');
    assert.equal(await status(put(card('A1B2C3D4'), device, 'Mehmet')), 401, 'device cannot add');
    assert.equal(await status(put(card('A1B2C3D4'), null, 'Mehmet')), 401, 'anonymous cannot add');
    for (const reader of [admin, operator, device]) {
        const read = await request('/safe_001/cards', reader);
        assert.equal(read.status, 200);
        assert.deepEqual(await read.json(), { '058215EB39B200': 'Ayse' });
    }
    assert.equal(await status(request('/safe_001/cards', null)), 401);

    // Validation: uid format, name format, reserved names.
    assert.equal(await status(add('a1b2c3d4', 'Lower', 1)), 401, 'uid must be uppercase hex');
    assert.equal(await status(add('A1B2C3', 'Short', 1)), 401, 'uid length 8/14/20');
    assert.equal(await status(add('A1B2C3D4', 'OWNER', 1)), 401, 'OWNER name reserved');
    assert.equal(await status(add('A1B2C3D4', 'owner', 1)), 401, 'OWNER name reserved (case)');
    assert.equal(await status(add('A1B2C3D4', 'KART-1', 1)), 401, 'KART-1 reserved');
    assert.equal(await status(add('A1B2C3D4', '   ', 1)), 401, 'whitespace-only name rejected');
    assert.equal(await status(add('A1B2C3D4', ' OWNER ', 1)), 401, 'padded reserved name rejected');
    assert.equal(await status(add('A1B2C3D4', 'bad"name', 1)), 401, 'no quotes in names');
    assert.equal(await status(add('A1B2C3D4', 'x'.repeat(25), 1)), 401, 'name max 24');
    assert.equal(await status(add('A1B2C3D4', 42, 1)), 401, 'name must be a string');
    assert.equal(await status(add('A1B2C3D4', 'Mehmet', 1)), 200);

    assert.equal(await status(add('A1B2C3D4', 'rEmOtE', 1)), 401);
    assert.equal(await status(put(card('ABCD1234'), admin, 'NoSlot')), 401);
    assert.equal(await status(add('ABCD1234', 'Race', 1)), 401);
    for (let i = 2; i < 10; i++) assert.equal(await status(add('ABC0000' + i, 'Card', i)), 200);
    assert.equal(await status(add('ABC00010', 'Overflow', 10)), 401);
    assert.equal(await status(request('/safe_001/cardSlots/s1', admin, { method: 'DELETE' })), 401);
    // Delete: admin only.
    assert.equal(await status(request(card('A1B2C3D4'), operator, { method: 'DELETE' })), 401);
    assert.equal(await status(request(card('A1B2C3D4'), admin, { method: 'DELETE' })), 200);

    assert.equal(await status(add('ABC00010', 'Replacement', 1)), 200);
    assert.equal(await status(request('/safe_001', admin, { method: 'PATCH',
        data: { 'cards/ABC00010': null, 'cardSlots/s1': null } })), 200);
    const race = await Promise.all(['AAAABBBB', 'CCCCDDDD'].map(uid => status(add(uid, 'Last', 1))));
    assert.deepEqual(race.sort(), [200, 401], 'only one writer gets the final slot');
    // Device claims exactly one request.
    const requestId = Date.now();
    const learn = '/safe_001/control/learn';
    assert.equal(await status(put(learn, operator, Date.now())), 401);
    assert.equal(await status(put(learn, admin, Date.now() - 20000)), 401, 'stale learn request');
    assert.equal(await status(put(learn, admin, requestId)), 200);
    assert.equal(await status(request(learn, device)), 200);
    assert.equal(await status(request(learn, admin)), 401, 'admin cannot read the learn channel');
    assert.equal(await status(put(learn, device, Date.now())), 401, 'device cannot start learn');
    assert.equal(await status(put(learn, device, -requestId)), 200, 'device consumes the request');

    // Learned card: only device publishes; only admin reads and clears.
    const learned = '/safe_001/control/learned';
    const payload = { requestId, uid: '058215EB39B200', at: { '.sv': 'timestamp' } };
    assert.equal(await status(put(learned, admin, payload)), 401, 'admin cannot forge a learned card');
    assert.equal(await status(put(learned, device, { requestId, uid: 'bad', at: { '.sv': 'timestamp' } })), 401);
    assert.equal(await status(put(learned, device, { ...payload, extra: 1 })), 401);
    assert.equal(await status(put(learned, device, { ...payload, requestId: requestId - 1 })), 401);
    assert.equal(await status(put(learned, device, payload)), 200);
    assert.equal(await status(request(learned, operator)), 401, 'operator cannot read learned card');
    const read = await request(learned, admin);
    assert.equal(read.status, 200);
    assert.equal((await read.json()).uid, '058215EB39B200');
    assert.equal(await status(request(learned, operator, { method: 'DELETE' })), 401);
    assert.equal(await status(request(learned, admin, { method: 'DELETE' })), 200);

    console.log('PASS: card admin-only writes, validation, learn handshake roles');
}

run().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
