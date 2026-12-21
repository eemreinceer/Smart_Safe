const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

// Exercise the real dashboard with a small DOM/SDK double; no Firebase writes.
const elements = new Map();
function element(id) {
    if (!elements.has(id)) {
        const classes = new Set();
        elements.set(id, {
            textContent: '', className: '', style: { setProperty() {} },
            classList: { add: x => classes.add(x), remove: x => classes.delete(x), contains: x => classes.has(x) },
            focus() {}, addEventListener() {}, append() {}, appendChild() {}, replaceChildren() { this.textContent = ''; },
            querySelector: selector => element(id + selector)
        });
    }
    return elements.get(id);
}

const listeners = new Map();
const detached = [];
function reference(key) {
    return {
        on(event, value, error) { listeners.set(key, { value, error }); },
        off() { detached.push(key); listeners.delete(key); },
        orderByKey() { return reference(key + ':order=key'); },
        orderByChild(field) { return reference(key + ':order=' + field); },
        limitToLast(count) { return reference(key + ':limit=' + count); }
    };
}
const intervals = new Map();
let nextInterval = 0;
const auth = {
    setPersistence() {}, onAuthStateChanged() {}, signOut() {}
};
const authFactory = () => auth;
authFactory.Auth = { Persistence: { SESSION: 'SESSION' } };
const context = vm.createContext({
    window: { SMARTSAFE_FIREBASE_CONFIG: { apiKey: 'test', databaseURL: 'test' } },
    firebase: { initializeApp() {}, database: () => ({ ref: reference }), auth: authFactory },
    document: {
        getElementById: element,
        createElement: () => ({ append() {}, appendChild() {}, addEventListener() {}, style: {} })
    },
    console: { log() {}, error() {} },
    setInterval(fn) { intervals.set(++nextInterval, fn); return nextInterval; },
    clearInterval(id) { intervals.delete(id); },
    Date, setTimeout
});
vm.runInContext(fs.readFileSync(path.join(__dirname, '../web/script.js'), 'utf8'), context);
const text = id => element(id).textContent;
const statusText = () => text('status-badge.topbar__status-text');
const statusListener = () => listeners.get('/safe_001/status');
const logsKey = '/safe_001/logs:order=received_at:limit=10';
const status = data => statusListener().value({ val: () => data });

context.startDashboard();
assert.equal(statusText(), 'Cihaz verisi bekleniyor');
assert.equal(text('lock-text'), 'BİLİNMİYOR');
statusListener().error({ code: 'PERMISSION_DENIED' });
assert.equal(statusText(), 'Görüntüleme yetkisi yok');
for (const callback of intervals.values()) callback();
assert.equal(statusText(), 'Görüntüleme yetkisi yok', 'refresh must preserve read errors');
assert.equal(text('lock-text'), 'BİLİNMİYOR');
listeners.get(logsKey).error({ code: 'PERMISSION_DENIED' });
assert.equal(text('log-count'), 'ERİŞİM HATASI');
const cardsListener = () => listeners.get('/safe_001/cards');
cardsListener().error({ code: 'PERMISSION_DENIED' });
assert.equal(text('cards-status'), 'Kart listesi okunamadı (yetki yok)');
listeners.get('/safe_001/cards').value({ val: () => ({ '058215EB39B200': 'Ayse' }) });
assert.equal(text('cards-count'), '2 kart', 'OWNER + 1 managed card');

status({ is_online: true, is_locked: false, last_seen: Math.floor(Date.now() / 1000) - 90 });
assert.equal(statusText(), 'Sistem Çevrimiçi', 'a 90-second heartbeat is still fresh');
assert.equal(text('device-status-text'), 'Çevrimiçi');
assert.equal(text('lock-text'), 'AÇIK');
assert.equal(text('lock-sub'), 'Son sürgü komutu açık');
const sidebarDot = element('sidebar-dot');
assert.equal(sidebarDot.classList.contains('online'), true, 'sidebar dot gets online class');
assert.equal(sidebarDot.classList.contains('offline'), false);
status({
    is_online: true, is_locked: true, last_seen: 0, heartbeat_ms: Date.now(),
    state: 'LOCKDOWN', wifi_rssi_dbm: -58, ip: '192.168.1.42', uptime_s: 3665,
    firmware: '2.1.0', freeHeap: 120832
});
assert.equal(statusText(), 'Sistem Çevrimiçi', 'use the server heartbeat when device RTC is unavailable');
assert.equal(text('device-status-text'), 'Lockdown aktif');
assert.equal(text('tel-wifi'), '-58 dBm · İyi');
assert.equal(text('tel-ip'), '192.168.1.42');
assert.equal(text('tel-uptime'), '1s 1dk');
assert.equal(text('tel-firmware'), 'v2.1.0 · 118 KB');
assert.equal(context.eventTimeText({ timestamp: 0, received_at: Date.now() }, true), 'Olay saati bilinmiyor');
const unlockButton = element('remote-unlock');
assert.equal(unlockButton.hidden, true, 'operators do not see unlock controls');
vm.runInContext('canRemoteUnlock = true', context);
const ready = {
    is_online: true, is_locked: true, remote_unlock: true, state: 'IDLE',
    last_seen: Math.floor(Date.now() / 1000)
};
status({ ...ready, cards_saved: '{"058215EB39B200":"Ayse"}' });
assert.match(text('cards-sync'), /doğruladı/);
status({ ...ready, cards_saved: 'null' });
assert.match(text('cards-sync'), /bekleniyor/);
const updates = context.cardUpdates({ ABCD1234: 'Old' }, {}, 'BBBB1234', 'New');
assert.equal(updates['cardSlots/s0'], 'ABCD1234', 'assign an existing legacy card');
assert.equal(updates['cardSlots/s1'], 'BBBB1234');
assert.throws(() => context.cardUpdates(Object.fromEntries(
    Array.from({ length: 10 }, (_, i) => ['ABC0000' + i, 'Card'])), {}, 'FFFF1234', 'New'));
vm.runInContext('isAdmin = true; pendingLearnId = 42; attachLearnedListener()', context);
const learned = id => listeners.get('/safe_001/control/learned').value({
    val: () => ({ requestId: id, uid: '11223344', at: Date.now() })
});
status({ ...ready, learn_ready: 41 });
assert.doesNotMatch(text('card-learn-status'), /Cihaz hazır/);
status({ ...ready, learn_ready: 42 });
assert.match(text('card-learn-status'), /Cihaz hazır/);
learned(41);
assert.equal(element('card-uid').value, '', 'ignore previous result');
learned(42);
assert.equal(element('card-uid').value, '11223344');
element('card-uid').value = '';
learned(42);
assert.equal(element('card-uid').value, '', 'consume only once');
status(ready);
assert.equal(unlockButton.hidden, false);
assert.equal(unlockButton.disabled, false);
assert.equal(element('remote-unlockspan').textContent, 'Uzaktan Kilidi Aç');
status({ ...ready, is_locked: false });
assert.equal(unlockButton.disabled, false, 'admins can also lock when unlocked');
assert.equal(element('remote-unlockspan').textContent, 'Kasayı Kilitle');
status({ ...ready, is_locked: false, state: 'OPEN_WARNING' });
assert.equal(text('device-status-text'), 'Kilit açık unutuldu');
assert.equal(text('lock-badge'), 'AÇIK UNUTULDU');
assert.equal(unlockButton.disabled, false, 'open-lock warning must not block remote locking');
assert.equal(element('remote-unlockspan').textContent, 'Kasayı Kilitle');
status({ ...ready, is_locked: undefined });
assert.equal(unlockButton.disabled, true, 'unknown lock state disables toggle button');
status({ ...ready, is_locked: false, state: 'LOCKDOWN' });
assert.equal(unlockButton.disabled, true);
status({ ...ready, is_locked: false, state: 'ALARM' });
assert.equal(unlockButton.disabled, true);
status({ ...ready, state: 'LOCKDOWN' });
assert.equal(unlockButton.disabled, true);
status({ ...ready, state: 'ALARM' });
assert.equal(unlockButton.disabled, true);

const emitLogs = entries => listeners.get(logsKey).value({
    numChildren: () => entries.length,
    forEach(cb) { entries.forEach(entry => cb({ val: () => entry })); }
});
emitLogs([{ event: 'AUTHORIZED', method: 'REMOTE:LOCK', timestamp: 1700000000 }]);
assert.equal(text('last-method-text'), 'Uzaktan Kilitleme');
emitLogs([{ event: 'AUTHORIZED', method: 'LOCK:OWNER', timestamp: 1700000000 }]);
assert.equal(text('last-method-text'), 'OWNER · Kilitledi');
const alarmButton = element('remote-alarm');
const otaButton = element('remote-ota');
const learnButton = element('card-learn');
const diagSection = element('diag-section');
const diagFetch = element('diag-fetch');
assert.equal(alarmButton.hidden, false, 'admins see alarm button');
assert.equal(alarmButton.disabled, true, 'alarm button disabled while alarm is already active');
assert.equal(otaButton.hidden, false, 'admins see OTA button');
assert.equal(otaButton.disabled, true, 'OTA button disabled while alarm is active');
assert.equal(learnButton.disabled, true, 'learn button disabled while alarm is active');
vm.runInContext('updateDiagAdmin()', context);
assert.equal(diagSection.hidden, false, 'admins see diagnostic logs section');
status(ready);
assert.equal(alarmButton.disabled, false, 'alarm button enabled for online admin when idle');
assert.equal(otaButton.disabled, false, 'OTA button enabled for online admin when idle');
assert.equal(learnButton.disabled, false, 'learn button enabled for online admin when idle');
assert.equal(diagFetch.disabled, false, 'diag fetch enabled for online admin');
status({ ...ready, is_online: false, state: 'OTA_UPDATE' });
assert.equal(statusText(), 'OTA Güncelleme Modu');
assert.equal(text('device-status-text'), 'OTA güncelleme modu — erişim kilitli');
assert.equal(text('lock-text'), 'BİLİNMİYOR');
assert.equal(unlockButton.disabled, true);
assert.equal(alarmButton.disabled, true);
assert.equal(otaButton.disabled, false, 'admin can close OTA mode at any time');
assert.equal(element('remote-otaspan').textContent, 'OTA Modunu Kapat');
assert.equal(learnButton.disabled, true);
assert.equal(diagFetch.disabled, true, 'diag fetch disabled during OTA mode');
status({ ...ready, remote_unlock: false });
assert.equal(unlockButton.disabled, true, 'firmware must advertise support');
status({ is_online: true, is_locked: true, last_seen: Math.floor(Date.now() / 1000) - 181 });
assert.equal(statusText(), 'Cihaz Çevrimdışı');
assert.equal(text('lock-text'), 'BİLİNMİYOR', 'stale data cannot assert a locked safe');
assert.equal(sidebarDot.classList.contains('offline'), true, 'sidebar dot gets offline class');
assert.equal(sidebarDot.classList.contains('online'), false);
assert.equal(text('tel-wifi'), '—', 'telemetry resets when offline');
assert.equal(text('tel-ip'), '—');
assert.equal(text('tel-uptime'), '—');
assert.equal(text('tel-firmware'), '—');
status({ is_online: true, is_locked: true, last_seen: Math.floor(Date.now() / 1000) + 3600 });
assert.equal(statusText(), 'Cihaz Çevrimdışı', 'future timestamps cannot stay online forever');
status(null);
assert.equal(statusText(), 'Cihaz kaydı yok');

context.startDashboard();
assert.equal(intervals.size, 2, 'restarting must not duplicate timers');
assert.equal(listeners.size, 3, 'restarting must not duplicate listeners (status, logs, cards)');
assert.ok(detached.includes(logsKey), 'detach the actual ordered and limited query');
assert.equal(statusText(), 'Cihaz verisi bekleniyor', 'previous account state is cleared');
element('login-password').value = 'secret123';
context.stopDashboard();
assert.equal(intervals.size, 0);
assert.equal(listeners.size, 0);
assert.equal(element('login-password').value, '', 'logout clears password field');
assert.equal(unlockButton.hidden, true, 'logout hides admin controls');
assert.equal(alarmButton.hidden, true, 'logout hides alarm button');
assert.equal(otaButton.hidden, true, 'logout hides OTA button');
assert.equal(diagSection.hidden, true, 'logout hides diagnostic logs section');
assert.equal(text('diag-output'), 'Henüz sistem logu çekilmedi.');
console.log('PASS: permissions, unknown lock state, heartbeat, telemetry, sidebar dot, OTA mode, diag logs, password cleanup, listener cleanup, remote controls & cards listener');
