// ========================================
// SmartSafe — Dashboard Script
// Firebase Realtime + Auth + Modern UI
// ========================================

const firebaseConfig = window.SMARTSAFE_FIREBASE_CONFIG;
if (!firebaseConfig || !firebaseConfig.apiKey || !firebaseConfig.databaseURL) {
    throw new Error('firebase-config.js eksik veya gecersiz');
}

firebase.initializeApp(firebaseConfig);
const db = firebase.database();
const auth = firebase.auth();

auth.setPersistence(firebase.auth.Auth.Persistence.SESSION);

// --- DOM Elements ---
const loginScreen = document.getElementById('login-screen');
const appContent = document.getElementById('app-content');
const loginForm = document.getElementById('login-form');
const loginEmail = document.getElementById('login-email');
const loginPass = document.getElementById('login-password');
const btnLogout = document.getElementById('btn-logout');

const lastMethodText = document.getElementById('last-method-text');
const lastTimeText = document.getElementById('last-time-text');
const logsContainer = document.getElementById('logs-container');
const logCount = document.getElementById('log-count');

const lockText = document.getElementById('lock-text');
const lockSub = document.getElementById('lock-sub');
const lockBadge = document.getElementById('lock-badge');
const lockRing = document.getElementById('lock-ring');
const svgLocked = document.getElementById('svg-locked');
const svgUnlocked = document.getElementById('svg-unlocked');
const remoteUnlockButton = document.getElementById('remote-unlock');
const remoteUnlockStatus = document.getElementById('remote-unlock-status');

const statusBadge = document.getElementById('status-badge');
const sidebarDot = document.getElementById('sidebar-dot');
const deviceStatusText = document.getElementById('device-status-text');

const cardsList = document.getElementById('cards-list');
const cardsCount = document.getElementById('cards-count');
const cardsAdmin = document.getElementById('cards-admin');
const cardsStatus = document.getElementById('cards-status');
const cardForm = document.getElementById('card-form');
const cardUidInput = document.getElementById('card-uid');
const cardNameInput = document.getElementById('card-name');
const cardLearnButton = document.getElementById('card-learn');
const cardLearnStatus = document.getElementById('card-learn-status');

const liveClock = document.getElementById('live-clock');
const currentDate = document.getElementById('current-date');

// --- AUTH ---
auth.onAuthStateChanged((user) => {
    if (user) {
        loginScreen.style.setProperty('display', 'none', 'important');
        appContent.style.setProperty('display', 'flex', 'important');
        startDashboard();
        user.getIdTokenResult().then(({ claims }) => {
            if (auth.currentUser !== user) return;
            canRemoteUnlock = claims.admin === true;
            isAdmin = claims.admin === true;
            updateRemoteUnlockButton();
            updateCardsAdmin();
            if (isAdmin) attachLearnedListener();
        }).catch(() => {});
    } else {
        loginScreen.style.setProperty('display', 'flex', 'important');
        appContent.style.setProperty('display', 'none', 'important');
        stopDashboard();
    }
});

loginForm.addEventListener('submit', (e) => {
    e.preventDefault();
    auth.signInWithEmailAndPassword(loginEmail.value, loginPass.value)
        .catch(err => alert("Hata: " + err.message));
});

btnLogout.addEventListener('click', (e) => { e.preventDefault(); auth.signOut(); });

// --- DASHBOARD CORE ---
let statusRef = null;
let logsRef = null;
let lastStatusData = null;
let isOnline = false;
let clockInterval = null;
let refreshInterval = null;
let statusLoaded = false;
let statusError = '';
let canRemoteUnlock = false;
let remoteUnlockPending = false;
const HEARTBEAT_TIMEOUT_SECONDS = 180;
const MAX_MANAGED_CARDS = 10;
const LEARN_WINDOW_MS = 30000;
const LEARN_RESPONSE_TIMEOUT_MS = LEARN_WINDOW_MS + 17000;
let pendingLearnId = null;
let cardsLoaded = false;
const CARD_UID_PATTERN = /^([0-9A-F]{8}|[0-9A-F]{14}|[0-9A-F]{20})$/;
const CARD_NAME_PATTERN = /^[A-Za-z0-9 _.-]{1,24}$/;
let cardsRef = null;
let learnedRef = null;
let managedCards = {};
let isAdmin = false;
let learnTimer = null;

function startDashboard() {
    stopDashboard();
    updateClock();
    updateDate();
    if (!clockInterval) clockInterval = setInterval(updateClock, 1000);

    updateUI(null);

    statusRef = db.ref('/safe_001/status');
    statusRef.on('value', (snapshot) => {
        statusLoaded = true;
        statusError = '';
        lastStatusData = snapshot.val();
        updateUI(lastStatusData);
        updateLearnReady(lastStatusData);
    }, (error) => {
        lastStatusData = null;
        statusError = String(error.code).toUpperCase().includes('PERMISSION_DENIED')
            ? 'Görüntüleme yetkisi yok'
            : 'Cihaz verisi okunamadı';
        updateUI(null);
        console.error('Status okuma hatası:', error.code);
    });

    cardsRef = db.ref('/safe_001/cards');
    cardsRef.on('value', (snapshot) => {
        cardsLoaded = true;
        managedCards = snapshot.val() || {};
        cardsStatus.textContent = '';
        renderCards();
    }, (error) => {
        cardsLoaded = false;
        managedCards = {};
        cardsStatus.textContent = 'Kart listesi okunamadı (yetki yok)';
        console.error('Kart listesi okuma hatası:', error.code);
        renderCards();
    });

    // SON 10 KAYIT İÇİN KESİN KOMUT
    // REST push keys preserve arrival order, including events without a valid RTC timestamp.
    logsRef = db.ref('/safe_001/logs').orderByKey().limitToLast(10);
    logsRef.on('value', (snapshot) => {
        console.log("Log güncellendi, kayıt sayısı:", snapshot.numChildren());
        updateLogs(snapshot);
    }, (error) => {
        logsContainer.textContent = 'Kayıtlar okunamadı. Dashboard hesabının yetkisini kontrol edin.';
        logCount.textContent = 'ERİŞİM HATASI';
        console.error('Log okuma hatası:', error.code);
    });

    if (!refreshInterval) {
        refreshInterval = setInterval(() => updateUI(lastStatusData), 5000);
    }
}

function stopDashboard() {
    if (statusRef) statusRef.off();
    if (logsRef) logsRef.off();
    if (cardsRef) cardsRef.off();
    if (learnedRef) learnedRef.off();
    cardsRef = null;
    learnedRef = null;
    if (learnTimer) clearTimeout(learnTimer);
    learnTimer = null;
    pendingLearnId = null;
    cardsLoaded = false;
    cardUidInput.value = '';
    cardNameInput.value = '';
    cardLearnButton.disabled = false;
    managedCards = {};
    isAdmin = false;
    cardsList.textContent = '';
    cardsCount.textContent = '0 kart';
    cardsStatus.textContent = '';
    cardLearnStatus.textContent = '';
    cardsAdmin.hidden = true;
    statusRef = null;
    logsRef = null;
    if (clockInterval) clearInterval(clockInterval);
    if (refreshInterval) clearInterval(refreshInterval);
    clockInterval = null;
    refreshInterval = null;
    lastStatusData = null;
    statusLoaded = false;
    statusError = '';
    isOnline = false;
    canRemoteUnlock = false;
    remoteUnlockPending = false;
    remoteUnlockStatus.textContent = '';
    lastMethodText.textContent = '—';
    lastTimeText.textContent = '—';
    logsContainer.replaceChildren();
    logCount.textContent = '0 kayıt';
    updateUI(null);
}

// --- UI UPDATES ---
function updateUI(data) {
    const statusText = statusBadge.querySelector('.topbar__status-text');
    const sidebarStatusText = document.getElementById('sidebar-status-text');
    if (!data) {
        isOnline = false;
        statusBadge.className = 'topbar__status-pill offline';
        const message = statusError || (statusLoaded ? 'Cihaz kaydı yok' : 'Cihaz verisi bekleniyor');
        statusText.textContent = message;
        deviceStatusText.textContent = statusError
            ? 'Dashboard için operator veya admin hesabı kullanın'
            : message;
        if (sidebarStatusText) sidebarStatusText.textContent = message;
        if (sidebarDot) sidebarDot.classList.remove('online');
        setLock(null);
        updateCardSync();
        updateRemoteUnlockButton();
        return;
    }
    
    const lastSeen = Number.isFinite(data.heartbeat_ms) ? data.heartbeat_ms / 1000 : data.last_seen;
    const age = Date.now() / 1000 - lastSeen;
    const deviceOnline = data.is_online === true && Number.isFinite(lastSeen) &&
        age >= -30 && age < HEARTBEAT_TIMEOUT_SECONDS;

    const sidebarDotEl = document.getElementById('sidebar-dot');

    if (deviceOnline) {
        isOnline = true;
        statusBadge.className = 'topbar__status-pill online';
        statusText.textContent = 'Sistem Çevrimiçi';
        deviceStatusText.textContent = data.state === 'LOCKDOWN' ? 'Lockdown aktif' :
            data.state === 'ALARM' ? 'Alarm aktif' : 'Çevrimiçi';
        if (sidebarStatusText) sidebarStatusText.textContent = 'Çevrimiçi';
        if (sidebarDotEl) sidebarDotEl.classList.add('online');
        setLock(typeof data.is_locked === 'boolean' ? data.is_locked : null);
    } else {
        isOnline = false;
        statusBadge.className = 'topbar__status-pill offline';

        statusText.textContent = 'Cihaz Çevrimdışı';
        deviceStatusText.textContent = 'Çevrimdışı — güncel heartbeat yok';
        if (sidebarStatusText) sidebarStatusText.textContent = 'Çevrimdışı';
        if (sidebarDotEl) sidebarDotEl.classList.remove('online');
        setLock(null);
    }
    updateCardSync();
    updateRemoteUnlockButton();
}

function updateCardSync() {
    const sync = document.getElementById('cards-sync');
    sync.textContent = 'Cihazdan kalıcı kayıt teyidi bekleniyor.';
    if (!cardsLoaded || !isOnline || !lastStatusData?.cards_saved) return;
    try {
        const saved = JSON.parse(lastStatusData.cards_saved) ?? {};
        const keys = Object.keys(managedCards);
        if (keys.length === Object.keys(saved).length && keys.every(uid => saved[uid] === managedCards[uid])) {
            sync.textContent = 'Cihaz son bildiriminde kart listesini NVS’de doğruladı.';
        }
    } catch { /* Unknown firmware format cannot confirm persistence. */ }
}

function updateRemoteUnlockButton() {
    remoteUnlockButton.hidden = !canRemoteUnlock;
    remoteUnlockButton.disabled = !canRemoteUnlock || !isOnline || remoteUnlockPending ||
        lastStatusData?.remote_unlock !== true || lastStatusData?.is_locked !== true ||
        lastStatusData?.state === 'LOCKDOWN' || lastStatusData?.state === 'ALARM';
}

remoteUnlockButton.addEventListener('click', async () => {
    if (remoteUnlockButton.disabled || !window.confirm('Kasayı uzaktan açmak istiyor musun?')) return;

    const user = auth.currentUser;
    remoteUnlockPending = true;
    updateRemoteUnlockButton();
    remoteUnlockStatus.textContent = 'İstek gönderiliyor…';
    try {
        const [connected, offset] = await Promise.all([
            db.ref('.info/connected').once('value'),
            db.ref('.info/serverTimeOffset').once('value')
        ]);
        if (auth.currentUser !== user) return;
        if (connected.val() !== true || !Number.isFinite(offset.val())) {
            remoteUnlockStatus.textContent = 'Firebase bağlantısı hazır değil.';
            return;
        }
        // Capture the time now so an SDK write delayed offline cannot become a fresh request.
        const issuedAt = Date.now() + offset.val();
        await db.ref('/safe_001/control/unlock').set(issuedAt);
        if (auth.currentUser === user) remoteUnlockStatus.textContent = 'İstek gönderildi. Sonucu olay kayıtlarından kontrol et.';
    } catch {
        if (auth.currentUser === user) remoteUnlockStatus.textContent = 'İstek kabul edilmedi. Birkaç saniye sonra tekrar deneyin.';
    } finally {
        if (auth.currentUser === user) {
            remoteUnlockPending = false;
            updateRemoteUnlockButton();
        }
    }
});

// --- AUTHORIZED CARDS ---
function updateCardsAdmin() {
    cardsAdmin.hidden = !isAdmin;
    renderCards();
}

function attachLearnedListener() {
    if (learnedRef) learnedRef.off();
    learnedRef = db.ref('/safe_001/control/learned');
    learnedRef.on('value', (snapshot) => {
        const learned = snapshot.val();
        if (!learned || !CARD_UID_PATTERN.test(String(learned.uid))) return;
        if (!pendingLearnId || learned.requestId !== pendingLearnId || !isAdmin) return;
        pendingLearnId = null;
        cardLearnButton.disabled = false;
        if (learnTimer) clearTimeout(learnTimer);
        learnTimer = null;
        cardUidInput.value = learned.uid;
        cardLearnStatus.textContent = 'Kart yakalandı: ' + learned.uid + ' — ad verip Ekle\'ye bas.';
        cardNameInput.focus();
    }, (error) => {
        console.error('Yakalanan kart okuma hatası:', error.code);
    });
}

function renderCards() {
    updateCardSync();
    cardsList.textContent = '';
    const owner = document.createElement('li');
    owner.className = 'cards-list__item cards-list__item--owner';
    const ownerName = document.createElement('span');
    ownerName.className = 'cards-list__name';
    ownerName.textContent = 'OWNER';
    const ownerTag = document.createElement('span');
    ownerTag.className = 'cards-list__tag';
    ownerTag.textContent = 'Gömülü ana kart · silinemez';
    owner.append(ownerName, ownerTag);
    cardsList.appendChild(owner);

    const uids = Object.keys(managedCards).sort();
    uids.forEach((uid) => {
        const item = document.createElement('li');
        item.className = 'cards-list__item';
        const name = document.createElement('span');
        name.className = 'cards-list__name';
        name.textContent = String(managedCards[uid]).slice(0, 24);
        const uidText = document.createElement('span');
        uidText.className = 'cards-list__uid';
        uidText.textContent = uid;
        item.append(name, uidText);
        if (isAdmin) {
            const remove = document.createElement('button');
            remove.type = 'button';
            remove.className = 'btn btn--danger cards-list__remove';
            remove.textContent = 'Sil';
            remove.addEventListener('click', () => removeCard(uid));
            item.appendChild(remove);
        }
        cardsList.appendChild(item);
    });
    cardsCount.textContent = (uids.length + 1) + ' kart';
}

// Preserve existing assignments. A concurrent write cannot displace a live UID.
function cardUpdates(cards, slots, uid, name) {
    const updates = { ['cards/' + uid]: name };
    const desired = new Set([...Object.keys(cards), uid]);
    const free = [];
    const assigned = new Set();
    for (let i = 0; i < MAX_MANAGED_CARDS; i++) {
        const key = 's' + i;
        if (desired.has(slots[key])) assigned.add(slots[key]);
        else free.push(key);
    }
    for (const id of desired) {
        if (assigned.has(id)) continue;
        if (!free.length) throw new Error('card capacity');
        updates['cardSlots/' + free.shift()] = id;
    }
    return updates;
}

async function removeCard(uid) {
    if (!isAdmin || !window.confirm(`${managedCards[uid]} (${uid}) kartı silinsin mi?`)) return;
    try {
        const user = auth.currentUser;
        const slots = (await db.ref('/safe_001/cardSlots').once('value')).val() || {};
        if (auth.currentUser !== user || !isAdmin) return;
        const updates = { ['cards/' + uid]: null };
        for (const [slot, value] of Object.entries(slots)) {
            if (value === uid) updates['cardSlots/' + slot] = null;
        }
        await db.ref('/safe_001').update(updates);
        cardsStatus.textContent = 'Kart Firebase’den silindi.';
    } catch {
        cardsStatus.textContent = 'Silme reddedildi (admin yetkisi gerekir).';
    }
}

cardForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (!isAdmin) return;
    const uid = cardUidInput.value.trim().toUpperCase();
    const name = cardNameInput.value.trim();
    if (!CARD_UID_PATTERN.test(uid)) { cardsStatus.textContent = 'UID 8, 14 veya 20 büyük hex karakter olmalı.'; return; }
    if (!CARD_NAME_PATTERN.test(name) || /^(OWNER|KART-1|REMOTE)$/i.test(name)) {
        cardsStatus.textContent = 'Ad 1-24 karakter (harf, rakam, boşluk, _ . -) olmalı; OWNER, KART-1 ve REMOTE kullanılamaz.'; return;
    }
    if (!(uid in managedCards) && Object.keys(managedCards).length >= MAX_MANAGED_CARDS) {
        cardsStatus.textContent = 'En fazla ' + MAX_MANAGED_CARDS + ' ek kart eklenebilir.'; return;
    }
    try {
        if (!cardsLoaded) throw new Error('cards unavailable');
        const user = auth.currentUser;
        const slots = (await db.ref('/safe_001/cardSlots').once('value')).val() || {};
        if (auth.currentUser !== user || !isAdmin) return;
        await db.ref('/safe_001').update(cardUpdates(managedCards, slots, uid, name));
        cardUidInput.value = '';
        cardNameInput.value = '';
        cardLearnStatus.textContent = '';
        cardsStatus.textContent = 'Kart Firebase’e kaydedildi.';
    } catch {
        cardsStatus.textContent = 'Kart kaydedilemedi. Listeyi ve yetkinizi kontrol edip tekrar deneyin.';
    }
});

function updateLearnReady(data) {
    if (!isAdmin || !isOnline || !pendingLearnId || data?.learn_ready !== pendingLearnId) return;
    cardLearnStatus.textContent = 'Cihaz hazır. Kartı okuyucuya yaklaştırın.';
}

cardLearnButton.addEventListener('click', async () => {
    if (!isAdmin) return;
    const user = auth.currentUser;
    cardUidInput.value = '';
    cardLearnButton.disabled = true;
    cardLearnStatus.textContent = 'Cihazın öğrenme onayı bekleniyor.';
    let requestId = null;
    try {
        const [connected, offset] = await Promise.all([
            db.ref('.info/connected').once('value'),
            db.ref('.info/serverTimeOffset').once('value')
        ]);
        if (auth.currentUser !== user) return;
        if (connected.val() !== true || !Number.isFinite(offset.val())) {
            cardLearnStatus.textContent = 'Firebase bağlantısı hazır değil.';
            return;
        }
        requestId = Date.now() + offset.val();
        pendingLearnId = requestId;
        learnTimer = setTimeout(() => {
            pendingLearnId = null;
            learnTimer = null;
            cardLearnButton.disabled = false;
            cardLearnStatus.textContent = 'Süre doldu. Kart yakalanmadı.';
        }, LEARN_RESPONSE_TIMEOUT_MS);
        await db.ref('/safe_001/control/learn').set(requestId);
    } catch {
        if (auth.currentUser === user && requestId !== null && pendingLearnId === requestId) {
            clearTimeout(learnTimer);
            learnTimer = null;
            pendingLearnId = null;
            cardLearnStatus.textContent = 'Öğrenme isteği reddedildi.';
        }
    } finally {
        if (auth.currentUser === user && !pendingLearnId) cardLearnButton.disabled = false;
    }
});


function setLock(locked) {
    if (locked !== true && locked !== false) {
        lockText.textContent = 'BİLİNMİYOR';
        lockBadge.textContent = 'BİLİNMİYOR';
        lockSub.textContent = 'Güncel kilit komutu alınamadı';
        lockSub.style.color = 'var(--text-muted)';
        lockText.style.color = 'var(--text-muted)';
        lockBadge.style.background = '';
        lockBadge.style.color = 'var(--text-muted)';
        lockRing.className = 'lock-ring unknown';
        svgLocked.style.display = 'none';
        svgUnlocked.style.display = 'none';
        return;
    }
    lockText.textContent = locked ? 'KİLİTLİ' : 'AÇIK';
    lockBadge.textContent = locked ? 'KİLİTLİ' : 'AÇIK';
    
    if (locked) {
        lockSub.textContent = 'Son sürgü komutu kilitli';
        lockSub.style.color = 'var(--text-muted)';
        lockText.style.color = '';
        lockBadge.style.background = '';
        lockBadge.style.color = '';
        lockRing.className = 'lock-ring locked';
        svgLocked.style.display = 'block';
        svgUnlocked.style.display = 'none';
    } else {
        lockSub.textContent = 'Son sürgü komutu açık';
        lockSub.style.color = '#10b981';
        lockText.style.color = '#10b981';
        lockBadge.style.background = 'rgba(16, 185, 129, 0.15)';
        lockBadge.style.color = '#10b981';
        lockRing.className = 'lock-ring unlocked';
        svgLocked.style.display = 'none';
        svgUnlocked.style.display = 'block';
    }
}

function updateLogs(snapshot) {
    logsContainer.replaceChildren();
    const items = [];
    
    snapshot.forEach(child => {
        items.push(child.val());
    });
    
    items.reverse();

    if (items.length === 0) {
        logsContainer.innerHTML = '<div class="logs-empty"><p>Henüz kayıt yok</p></div>';
        logCount.textContent = '0 kayıt';
        return;
    }

    // Üstteki Stat Kartlarını Güncelle
    const latest = items[0];
    let mStr = latest.event === 'AUTHORIZED' ? (latest.method === 'REMOTE' ? 'Uzaktan Erişim' : isOwnerMethod(latest.method) ? 'OWNER' : 'RFID: ' + (latest.method || '?')) :
               latest.event === 'UNAUTHORIZED' ? 'Yetkisiz Giriş' : (latest.method || '?');
    lastMethodText.textContent = mStr;
    lastTimeText.textContent = eventTimeText(latest, true);

    // Listeyi Doldur
    items.forEach(log => {
        let tagClass = 'log-item__method-tag--unknown';
        let mTag = log.method || 'Bilinmiyor';

        if (log.event === 'AUTHORIZED' && log.method === 'REMOTE') {
            tagClass = 'log-item__method-tag--remote'; mTag = 'Uzaktan Erişim';
        } else if (log.event === 'AUTHORIZED') {
            tagClass = 'log-item__method-tag--rfid'; mTag = isOwnerMethod(log.method) ? 'OWNER' : 'RFID: ' + log.method;
        } else if (log.event === 'UNAUTHORIZED') {
            tagClass = 'log-item__method-tag--danger'; mTag = 'Yetkisiz Giriş';
        }

        const hasPhoto = typeof log.photo_base64 === 'string' &&
            /^data:image\/jpeg;base64,[A-Za-z0-9+/=]+$/.test(log.photo_base64) &&
            log.photo_base64.length <= 150000;

        const item = document.createElement('div');
        item.className = 'log-item';

        const image = document.createElement('img');
        image.className = 'log-item__photo';
        image.src = hasPhoto ? log.photo_base64 : 'data:image/svg+xml,%3Csvg xmlns="http://www.w3.org/2000/svg" width="72" height="72"%3E%3Crect width="72" height="72" fill="%23202738"/%3E%3C/svg%3E';
        image.alt = hasPhoto ? 'Erişim olayı fotoğrafı' : 'Fotoğraf kaydı yok';
        image.title = image.alt;

        const info = document.createElement('div');
        info.className = 'log-item__info';
        const time = document.createElement('span');
        time.className = 'log-item__time';
        time.textContent = eventTimeText(log, false);
        const method = document.createElement('span');
        method.className = `log-item__method-tag ${tagClass}`;
        method.textContent = String(mTag).slice(0, 64);

        info.append(time, method);
        item.append(image, info);
        logsContainer.appendChild(item);
    });
    logCount.textContent = items.length + " kayıt";
}

// Yetkili tekil kart: yeni firmware 'OWNER', eski kayıtlar 'KART-1' gönderir.
function isOwnerMethod(method) {
    return method === 'OWNER' || method === 'KART-1';
}

function eventTimeText(log, includeDate) {
    if (!Number.isFinite(log.timestamp) || log.timestamp < 1000000000) return 'Olay saati bilinmiyor';
    const options = { hour: '2-digit', minute: '2-digit' };
    if (includeDate) Object.assign(options, { day: '2-digit', month: 'short' });
    return new Date(log.timestamp * 1000).toLocaleString('tr-TR', options);
}

function showToast(m, t) {
    const toast = document.createElement('div');
    const bg = t === 'error' ? '#ef4444' : '#10b981';
    toast.style.cssText = `position:fixed; bottom:20px; left:50%; transform:translateX(-50%); padding:12px 24px; background:${bg}; color:white; border-radius:12px; z-index:9999; font-size:14px; font-weight:500; box-shadow:0 4px 20px rgba(0,0,0,0.3);`;
    toast.textContent = m;
    document.body.appendChild(toast);
    setTimeout(() => toast.remove(), 3500);
}

function updateClock() { if(liveClock) liveClock.textContent = new Date().toLocaleTimeString('tr-TR'); }
function updateDate() { if(currentDate) currentDate.textContent = new Date().toLocaleDateString('tr-TR', {weekday:'long', year:'numeric', month:'long', day:'numeric'}); }

logsContainer.addEventListener('click', e => {
    if (e.target.tagName === 'IMG') {
        document.getElementById('zoomed-image').src = e.target.src;
        document.getElementById('image-modal-overlay').classList.add('active');
    }
});
document.getElementById('image-modal-close').onclick = () => document.getElementById('image-modal-overlay').classList.remove('active');
