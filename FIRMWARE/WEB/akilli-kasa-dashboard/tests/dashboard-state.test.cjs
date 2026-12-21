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
            classList: { add: x => classes.add(x), remove: x => classes.delete(x) },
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
const logsKey = '/safe_001/logs:order=key:limit=10';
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
status({ is_online: true, is_locked: true, last_seen: 0, heartbeat_ms: Date.now(), state: 'LOCKDOWN' });
assert.equal(statusText(), 'Sistem Çevrimiçi', 'use the server heartbeat when device RTC is unavailable');
assert.equal(text('device-status-text'), 'Lockdown aktif');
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
status({ ...ready, state: 'LOCKDOWN' });
assert.equal(unlockButton.disabled, true);
status({ ...ready, state: 'ALARM' });
assert.equal(unlockButton.disabled, true);
status({ ...ready, remote_unlock: false });
assert.equal(unlockButton.disabled, true, 'firmware must advertise support');
status({ is_online: true, is_locked: true, last_seen: Math.floor(Date.now() / 1000) - 181 });
assert.equal(statusText(), 'Cihaz Çevrimdışı');
assert.equal(text('lock-text'), 'BİLİNMİYOR', 'stale data cannot assert a locked safe');
status({ is_online: true, is_locked: true, last_seen: Math.floor(Date.now() / 1000) + 3600 });
assert.equal(statusText(), 'Cihaz Çevrimdışı', 'future timestamps cannot stay online forever');
status(null);
assert.equal(statusText(), 'Cihaz kaydı yok');

context.startDashboard();
assert.equal(intervals.size, 2, 'restarting must not duplicate timers');
assert.equal(listeners.size, 3, 'restarting must not duplicate listeners (status, logs, cards)');
assert.ok(detached.includes(logsKey), 'detach the actual ordered and limited query');
assert.equal(statusText(), 'Cihaz verisi bekleniyor', 'previous account state is cleared');
context.stopDashboard();
assert.equal(intervals.size, 0);
assert.equal(listeners.size, 0);
assert.equal(unlockButton.hidden, true, 'logout hides admin controls');
console.log('PASS: permissions, unknown lock state, heartbeat, account reset, listener cleanup, remote unlock availability, cards listener');
