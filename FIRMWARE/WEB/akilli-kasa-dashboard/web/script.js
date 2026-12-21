// ========================================
// SmartSafe — Dashboard Script
// Firebase Realtime + Auth + Minimalist UI
// ========================================

const firebaseConfig = window.SMARTSAFE_FIREBASE_CONFIG;
if (!firebaseConfig || !firebaseConfig.apiKey || !firebaseConfig.databaseURL) {
    throw new Error('firebase-config.js eksik veya gecersiz');
}

firebase.initializeApp(firebaseConfig);
const db = firebase.database();
const auth = firebase.auth();

// --- DOM Elements ---
const loginScreen = document.getElementById('login-screen');
const appContent = document.getElementById('app-content');
const loginForm = document.getElementById('login-form');
const loginEmail = document.getElementById('login-email');
const loginPass = document.getElementById('login-password');
const loginBtn = document.getElementById('login-btn');
const loginError = document.getElementById('login-error');
const btnLogout = document.getElementById('btn-logout');

const sidebar = document.getElementById('sidebar');
const sidebarOverlay = document.getElementById('sidebar-overlay');
const menuToggle = document.getElementById('menu-toggle');
const navDashboard = document.getElementById('nav-dashboard');
const navLogs = document.getElementById('nav-logs');
const navCards = document.getElementById('nav-cards');
const navDiag = document.getElementById('nav-diag');
const userEmailEl = document.getElementById('user-email');
const userRoleEl = document.getElementById('user-role');
const themeToggle = document.getElementById('theme-toggle');
const themeToggleLabel = document.getElementById('theme-toggle-label');

const lastMethodText = document.getElementById('last-method-text');
const lastTimeText = document.getElementById('last-time-text');
const logsContainer = document.getElementById('logs-container');
const logCount = document.getElementById('log-count');
const logFilter = document.getElementById('log-filter');

const lockText = document.getElementById('lock-text');
const lockSub = document.getElementById('lock-sub');
const lockBadge = document.getElementById('lock-badge');
const lockRing = document.getElementById('lock-ring');
const svgLocked = document.getElementById('svg-locked');
const svgUnlocked = document.getElementById('svg-unlocked');
const svgUnknown = document.getElementById('svg-unknown');
const remoteUnlockButton = document.getElementById('remote-unlock');
const remoteAlarmButton = document.getElementById('remote-alarm');
const remoteOtaButton = document.getElementById('remote-ota');
const remoteUnlockStatus = document.getElementById('remote-unlock-status');

const statusBadge = document.getElementById('status-badge');
const sidebarDot = document.getElementById('sidebar-dot');
const deviceStatusText = document.getElementById('device-status-text');

const telWifi = document.getElementById('tel-wifi');
const telIp = document.getElementById('tel-ip');
const telUptime = document.getElementById('tel-uptime');
const telFirmware = document.getElementById('tel-firmware');
const footerVersion = document.getElementById('footer-version');

const cardsList = document.getElementById('cards-list');
const cardsCount = document.getElementById('cards-count');
const cardsAdmin = document.getElementById('cards-admin');
const cardsStatus = document.getElementById('cards-status');
const cardForm = document.getElementById('card-form');
const cardUidInput = document.getElementById('card-uid');
const cardNameInput = document.getElementById('card-name');
const cardLearnButton = document.getElementById('card-learn');
const cardLearnStatus = document.getElementById('card-learn-status');

const diagSection = document.getElementById('diag-section');
const diagMeta = document.getElementById('diag-meta');
const diagOutput = document.getElementById('diag-output');
const diagStatus = document.getElementById('diag-status');
const diagFetchButton = document.getElementById('diag-fetch');
const diagClearButton = document.getElementById('diag-clear');

const liveClock = document.getElementById('live-clock');
const currentDate = document.getElementById('current-date');

const confirmOverlay = document.getElementById('confirm-modal-overlay');
const confirmIcon = document.getElementById('confirm-modal-icon');
const confirmTitle = document.getElementById('confirm-modal-title');
const confirmDesc = document.getElementById('confirm-modal-desc');
const confirmCancel = document.getElementById('confirm-modal-cancel');
const confirmOk = document.getElementById('confirm-modal-ok');

const imageModalOverlay = document.getElementById('image-modal-overlay');
const imageModalClose = document.getElementById('image-modal-close');
const zoomedImage = document.getElementById('zoomed-image');
const zoomedCaption = document.getElementById('zoomed-caption');
const toastContainer = document.getElementById('toast-container');

// --- THEME ---
function getCurrentTheme() {
    if (typeof document.documentElement !== 'undefined' && document.documentElement.getAttribute) {
        return document.documentElement.getAttribute('data-theme') === 'dark' ? 'dark' : 'light';
    }
    return 'light';
}

function applyTheme(theme) {
    const next = theme === 'dark' ? 'dark' : 'light';
    if (typeof document.documentElement !== 'undefined' && document.documentElement.setAttribute) {
        document.documentElement.setAttribute('data-theme', next);
    }
    if (themeToggleLabel) {
        themeToggleLabel.textContent = next === 'dark' ? 'Açık Tema' : 'Koyu Tema';
    }
    try {
        if (typeof localStorage !== 'undefined') localStorage.setItem('smartsafe-theme', next);
    } catch { /* Ignore storage restrictions. */ }
}

function initTheme() {
    let saved = null;
    try {
        if (typeof localStorage !== 'undefined') saved = localStorage.getItem('smartsafe-theme');
    } catch { /* Ignore storage restrictions. */ }
    applyTheme(saved === 'dark' ? 'dark' : getCurrentTheme());
}

initTheme();
if (themeToggle) {
    themeToggle.addEventListener('click', () => {
        applyTheme(getCurrentTheme() === 'dark' ? 'light' : 'dark');
    });
}

// --- SIDEBAR & MOBILE NAV ---
function closeMobileSidebar() {
    if (sidebar && sidebar.classList) sidebar.classList.remove('open');
    if (sidebarOverlay && sidebarOverlay.classList) sidebarOverlay.classList.remove('active');
    if (menuToggle && menuToggle.setAttribute) menuToggle.setAttribute('aria-expanded', 'false');
}

function toggleMobileSidebar() {
    const isOpen = sidebar && sidebar.classList && sidebar.classList.contains
        ? sidebar.classList.contains('open')
        : false;
    if (isOpen) {
        closeMobileSidebar();
    } else {
        if (sidebar && sidebar.classList) sidebar.classList.add('open');
        if (sidebarOverlay && sidebarOverlay.classList) sidebarOverlay.classList.add('active');
        if (menuToggle && menuToggle.setAttribute) menuToggle.setAttribute('aria-expanded', 'true');
    }
}

if (menuToggle) menuToggle.addEventListener('click', toggleMobileSidebar);
if (sidebarOverlay) sidebarOverlay.addEventListener('click', closeMobileSidebar);

const navItems = [navDashboard, navLogs, navCards, navDiag].filter(Boolean);
navItems.forEach((link) => {
    link.addEventListener('click', () => {
        navItems.forEach(item => item.classList && item.classList.remove('sidebar__link--active'));
        if (link.classList) link.classList.add('sidebar__link--active');
        closeMobileSidebar();
    });
});

// --- CONFIRM MODAL ---
let pendingConfirmResolve = null;

function resolveConfirm(result) {
    if (confirmOverlay && confirmOverlay.classList) confirmOverlay.classList.remove('active');
    if (confirmOverlay && confirmOverlay.setAttribute) confirmOverlay.setAttribute('aria-hidden', 'true');
    if (pendingConfirmResolve) {
        const done = pendingConfirmResolve;
        pendingConfirmResolve = null;
        done(result);
    }
}

function showConfirmModal(options) {
    if (!confirmOverlay || typeof document.addEventListener !== 'function') {
        if (typeof window !== 'undefined' && typeof window.confirm === 'function') {
            return Promise.resolve(window.confirm(options.description || options.title || 'Onaylıyor musun?'));
        }
        return Promise.resolve(false);
    }
    if (pendingConfirmResolve) resolveConfirm(false);
    if (confirmTitle) confirmTitle.textContent = options.title || 'İşlemi Onayla';
    if (confirmDesc) confirmDesc.textContent = options.description || '';
    if (confirmOk) {
        confirmOk.textContent = options.confirmLabel || 'Onayla';
        confirmOk.className = options.danger ? 'btn btn--danger' : 'btn btn--primary';
    }
    if (confirmIcon) {
        confirmIcon.className = options.danger ? 'modal__icon modal__icon--danger' : 'modal__icon';
    }
    confirmOverlay.classList.add('active');
    if (confirmOverlay.setAttribute) confirmOverlay.setAttribute('aria-hidden', 'false');
    if (confirmCancel && confirmCancel.focus) confirmCancel.focus();
    return new Promise((resolve) => {
        pendingConfirmResolve = resolve;
    });
}

if (confirmCancel) confirmCancel.addEventListener('click', () => resolveConfirm(false));
if (confirmOk) confirmOk.addEventListener('click', () => resolveConfirm(true));
if (confirmOverlay) {
    confirmOverlay.addEventListener('click', (e) => {
        if (e.target === confirmOverlay) resolveConfirm(false);
    });
}

// --- IMAGE LIGHTBOX ---
function closeImageModal() {
    if (imageModalOverlay && imageModalOverlay.classList) imageModalOverlay.classList.remove('active');
    if (imageModalOverlay && imageModalOverlay.setAttribute) imageModalOverlay.setAttribute('aria-hidden', 'true');
    if (zoomedImage) {
        if (typeof zoomedImage.removeAttribute === 'function') zoomedImage.removeAttribute('src');
        else zoomedImage.src = '';
    }
    if (zoomedCaption) zoomedCaption.textContent = '';
}

if (imageModalClose) imageModalClose.addEventListener('click', closeImageModal);
if (imageModalOverlay) {
    imageModalOverlay.addEventListener('click', (e) => {
        if (e.target === imageModalOverlay) closeImageModal();
    });
}

if (typeof document.addEventListener === 'function') {
    document.addEventListener('keydown', (e) => {
        if (e.key !== 'Escape') return;
        if (pendingConfirmResolve) resolveConfirm(false);
        closeImageModal();
        closeMobileSidebar();
    });
}

// --- AUTH ---
function formatLoginError(err) {
    const code = err && err.code ? String(err.code) : '';
    if (code === 'auth/invalid-email') return 'Geçerli bir e-posta adresi girin.';
    if (code === 'auth/user-not-found' || code === 'auth/wrong-password' || code === 'auth/invalid-credential') {
        return 'E-posta veya şifre hatalı.';
    }
    if (code === 'auth/too-many-requests') return 'Çok fazla başarısız deneme. Biraz sonra tekrar deneyin.';
    if (code === 'auth/network-request-failed') return 'Ağ bağlantısı kurulamadı. İnternet bağlantınızı kontrol edin.';
    return 'Giriş yapılamadı. Bilgilerinizi kontrol edip tekrar deneyin.';
}

function showLoginView() {
    if (loginScreen.classList) loginScreen.classList.remove('is-hidden');
    if (appContent.classList) appContent.classList.add('is-hidden');
    loginScreen.style.setProperty('display', 'flex', 'important');
    appContent.style.setProperty('display', 'none', 'important');
}

function showAppView() {
    if (loginScreen.classList) loginScreen.classList.add('is-hidden');
    if (appContent.classList) appContent.classList.remove('is-hidden');
    loginScreen.style.setProperty('display', 'none', 'important');
    appContent.style.setProperty('display', 'flex', 'important');
}

auth.onAuthStateChanged((user) => {
    if (user) {
        if (loginError) loginError.textContent = '';
        user.getIdTokenResult(true).then(({ claims }) => {
            if (auth.currentUser !== user) return;
            const hasAdmin = claims && claims.admin === true;
            const hasOperator = claims && claims.operator === true;
            if (!hasAdmin && !hasOperator) {
                if (loginError) loginError.textContent = 'Bu hesabın panel görüntüleme yetkisi yok.';
                showLoginView();
                stopDashboard();
                const res = auth.signOut();
                if (res && typeof res.catch === 'function') res.catch(() => {});
                return;
            }
            showAppView();
            if (userEmailEl) userEmailEl.textContent = user.email || '—';
            startDashboard();
            canRemoteUnlock = hasAdmin;
            isAdmin = hasAdmin;
            if (userRoleEl) {
                userRoleEl.textContent = isAdmin ? 'Admin' : 'Operatör';
                userRoleEl.className = isAdmin ? 'role-badge role-badge--admin' : 'role-badge';
            }
            updateRemoteUnlockButton();
            updateRemoteAlarmButton();
            updateRemoteOtaButton();
            updateCardsAdmin();
            updateDiagAdmin();
            if (isAdmin) {
                attachLearnedListener();
                attachDiagListener();
            }
        }).catch(() => {
            if (auth.currentUser !== user) return;
            if (loginError) loginError.textContent = 'Oturum yetkileri doğrulanamadı. Lütfen tekrar giriş yapın.';
            showLoginView();
            stopDashboard();
            const res = auth.signOut();
            if (res && typeof res.catch === 'function') res.catch(() => {});
        });
    } else {
        showLoginView();
        closeMobileSidebar();
        resolveConfirm(false);
        closeImageModal();
        stopDashboard();
    }
});

loginForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (loginError) loginError.textContent = '';
    if (loginBtn) {
        loginBtn.disabled = true;
        loginBtn.textContent = 'Giriş yapılıyor...';
    }
    try {
        await auth.setPersistence(firebase.auth.Auth.Persistence.SESSION);
        await auth.signInWithEmailAndPassword(loginEmail.value.trim(), loginPass.value);
    } catch (err) {
        if (loginError) loginError.textContent = formatLoginError(err);
    } finally {
        loginPass.value = '';
        if (loginBtn) {
            loginBtn.disabled = false;
            loginBtn.textContent = 'Giriş Yap';
        }
    }
});

btnLogout.addEventListener('click', (e) => {
    e.preventDefault();
    const res = auth.signOut();
    if (res && typeof res.catch === 'function') {
        res.catch(() => showToast('Çıkış yapılırken bir hata oluştu.', 'error'));
    }
});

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
let remoteAlarmPending = false;
let remoteOtaPending = false;
let diagPending = false;
let diagRef = null;
const HEARTBEAT_TIMEOUT_SECONDS = 180;
const MAX_MANAGED_CARDS = 10;
const LEARN_WINDOW_MS = 30000;
const LEARN_RESPONSE_TIMEOUT_MS = LEARN_WINDOW_MS + 17000;
let pendingLearnId = null;
let cardsLoaded = false;
const CARD_UID_PATTERN = /^([0-9A-F]{8}|[0-9A-F]{14}|[0-9A-F]{20})$/;
const CARD_NAME_PATTERN = /^[A-Za-z0-9_.-]([A-Za-z0-9 _.-]{0,22}[A-Za-z0-9_.-])?$/;
let cardsRef = null;
let learnedRef = null;
let managedCards = {};
let isAdmin = false;
let learnTimer = null;
let latestLogs = [];
let activeLogFilter = 'all';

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

    // Server-enforced arrival time prevents a compromised device key from blinding limitToLast(10).
    logsRef = db.ref('/safe_001/logs').orderByChild('received_at').limitToLast(10);
    logsRef.on('value', (snapshot) => {
        console.log("Log güncellendi, kayıt sayısı:", snapshot.numChildren());
        updateLogs(snapshot);
    }, (error) => {
        latestLogs = [];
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
    if (diagRef) diagRef.off();
    cardsRef = null;
    learnedRef = null;
    diagRef = null;
    diagPending = false;
    if (diagSection) diagSection.hidden = true;
    if (navDiag) navDiag.hidden = true;
    if (diagOutput) diagOutput.textContent = 'Henüz sistem logu çekilmedi.';
    if (diagMeta) diagMeta.textContent = '—';
    if (diagStatus) diagStatus.textContent = '';
    if (diagFetchButton) diagFetchButton.disabled = true;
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
    remoteAlarmPending = false;
    remoteOtaPending = false;
    remoteUnlockStatus.textContent = '';
    if (loginPass) loginPass.value = '';
    if (loginEmail) loginEmail.value = '';
    closeImageModal();
    if (userEmailEl) userEmailEl.textContent = '—';
    if (userRoleEl) {
        userRoleEl.textContent = '—';
        userRoleEl.className = 'role-badge';
    }
    latestLogs = [];
    activeLogFilter = 'all';
    lastMethodText.textContent = '—';
    lastTimeText.textContent = '—';
    logsContainer.replaceChildren();
    logCount.textContent = '0 kayıt';
    updateUI(null);
}

// --- TELEMETRY ---
function formatUptime(seconds) {
    if (!Number.isFinite(seconds) || seconds < 0) return '—';
    const total = Math.floor(seconds);
    const days = Math.floor(total / 86400);
    const hours = Math.floor((total % 86400) / 3600);
    const mins = Math.floor((total % 3600) / 60);
    const secs = total % 60;
    if (days > 0) return `${days}g ${hours}s`;
    if (hours > 0) return `${hours}s ${mins}dk`;
    if (mins > 0) return `${mins}dk ${secs}sn`;
    return `${secs}sn`;
}

function updateTelemetry(data, online) {
    if (!online || !data) {
        if (telWifi) telWifi.textContent = '—';
        if (telIp) telIp.textContent = '—';
        if (telUptime) telUptime.textContent = '—';
        if (telFirmware) telFirmware.textContent = '—';
        if (footerVersion) footerVersion.textContent = 'SmartSafe · SAFE-001';
        return;
    }

    if (telWifi) {
        if (Number.isFinite(data.wifi_rssi_dbm)) {
            const quality = data.wifi_rssi_dbm >= -65 ? 'İyi' :
                            data.wifi_rssi_dbm >= -78 ? 'Orta' : 'Zayıf';
            telWifi.textContent = `${data.wifi_rssi_dbm} dBm · ${quality}`;
        } else {
            telWifi.textContent = '—';
        }
    }

    if (telIp) {
        telIp.textContent = (typeof data.ip === 'string' && data.ip.trim()) ? data.ip.trim() : '—';
    }

    if (telUptime) {
        telUptime.textContent = formatUptime(data.uptime_s);
    }

    const fw = (typeof data.firmware === 'string' && data.firmware.trim()) ? data.firmware.trim() : '';
    const heapKb = Number.isFinite(data.freeHeap) && data.freeHeap > 0 ? Math.round(data.freeHeap / 1024) : null;
    if (telFirmware) {
        if (fw && heapKb !== null) telFirmware.textContent = `v${fw} · ${heapKb} KB`;
        else if (fw) telFirmware.textContent = `v${fw}`;
        else if (heapKb !== null) telFirmware.textContent = `${heapKb} KB`;
        else telFirmware.textContent = '—';
    }

    if (footerVersion) {
        footerVersion.textContent = fw ? `SmartSafe v${fw} · SAFE-001` : 'SmartSafe · SAFE-001';
    }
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
        if (sidebarDot) {
            sidebarDot.classList.remove('online');
            sidebarDot.classList.remove('offline');
        }
        setLock(null);
        updateTelemetry(null, false);
        updateCardSync();
        updateRemoteUnlockButton();
        updateRemoteAlarmButton();
        updateRemoteOtaButton();
        updateCardLearnButton();
        updateDiagFetchButton();
        return;
    }

    const lastSeen = Number.isFinite(data.heartbeat_ms) ? data.heartbeat_ms / 1000 : data.last_seen;
    const age = Date.now() / 1000 - lastSeen;
    const isOtaState = data.state === 'OTA_UPDATE';
    const deviceOnline = !isOtaState && data.is_online === true && Number.isFinite(lastSeen) &&
        age >= -30 && age < HEARTBEAT_TIMEOUT_SECONDS;

    const sidebarDotEl = document.getElementById('sidebar-dot');

    if (deviceOnline) {
        isOnline = true;
        statusBadge.className = 'topbar__status-pill online';
        statusText.textContent = 'Sistem Çevrimiçi';
        deviceStatusText.textContent = data.state === 'LOCKDOWN' ? 'Lockdown aktif' :
            data.state === 'ALARM' ? 'Alarm aktif' :
            data.state === 'OPEN_WARNING' ? 'Kilit açık unutuldu' : 'Çevrimiçi';
        if (sidebarStatusText) sidebarStatusText.textContent = 'Çevrimiçi';
        if (sidebarDotEl) {
            sidebarDotEl.classList.add('online');
            sidebarDotEl.classList.remove('offline');
        }
        setLock(typeof data.is_locked === 'boolean' ? data.is_locked : null, data.state);
        updateTelemetry(data, true);
    } else if (isOtaState) {
        isOnline = false;
        statusBadge.className = 'topbar__status-pill offline';
        statusText.textContent = 'OTA Güncelleme Modu';
        deviceStatusText.textContent = 'OTA güncelleme modu — erişim kilitli';
        if (sidebarStatusText) sidebarStatusText.textContent = 'OTA Modu';
        if (sidebarDotEl) {
            sidebarDotEl.classList.remove('online');
            sidebarDotEl.classList.add('offline');
        }
        setLock(null);
        updateTelemetry(null, false);
    } else {
        isOnline = false;
        statusBadge.className = 'topbar__status-pill offline';
        statusText.textContent = 'Cihaz Çevrimdışı';
        deviceStatusText.textContent = 'Çevrimdışı — güncel heartbeat yok';
        if (sidebarStatusText) sidebarStatusText.textContent = 'Çevrimdışı';
        if (sidebarDotEl) {
            sidebarDotEl.classList.remove('online');
            sidebarDotEl.classList.add('offline');
        }
        setLock(null);
        updateTelemetry(null, false);
    }
    updateCardSync();
    updateRemoteUnlockButton();
    updateRemoteAlarmButton();
    updateRemoteOtaButton();
    updateCardLearnButton();
    updateDiagFetchButton();
}

function updateCardSync() {
    const sync = document.getElementById('cards-sync');
    sync.textContent = 'Cihazdan kalıcı kayıt teyidi bekleniyor.';
    if (!cardsLoaded || !isOnline || !lastStatusData?.cards_saved) return;
    try {
        const saved = JSON.parse(lastStatusData.cards_saved);
        if (!saved || typeof saved !== 'object' || Array.isArray(saved)) return;
        const keys = Object.keys(managedCards);
        if (keys.length === Object.keys(saved).length &&
            keys.every(uid => Object.prototype.hasOwnProperty.call(saved, uid) && saved[uid] === managedCards[uid])) {
            sync.textContent = 'Cihaz son bildiriminde kart listesini NVS’de doğruladı.';
        }
    } catch { /* Unknown firmware format cannot confirm persistence. */ }
}

function updateRemoteUnlockButton() {
    remoteUnlockButton.hidden = !canRemoteUnlock;
    const isUnlocked = lastStatusData?.is_locked === false;
    const label = remoteUnlockButton.querySelector('span');
    if (label) label.textContent = isUnlocked ? 'Kasayı Kilitle' : 'Uzaktan Kilidi Aç';
    remoteUnlockButton.disabled = !canRemoteUnlock || !isOnline || remoteUnlockPending ||
        lastStatusData?.remote_unlock !== true || typeof lastStatusData?.is_locked !== 'boolean' ||
        lastStatusData?.state === 'LOCKDOWN' || lastStatusData?.state === 'ALARM' ||
        lastStatusData?.state === 'OTA_UPDATE';
}

function updateRemoteAlarmButton() {
    if (!remoteAlarmButton) return;
    remoteAlarmButton.hidden = !isAdmin;
    remoteAlarmButton.disabled = !isAdmin || !isOnline || remoteAlarmPending ||
        lastStatusData?.state === 'ALARM' || lastStatusData?.state === 'OTA_UPDATE';
}

function updateRemoteOtaButton() {
    if (!remoteOtaButton) return;
    const isOtaState = lastStatusData?.state === 'OTA_UPDATE';
    const label = remoteOtaButton.querySelector('span');
    if (label) label.textContent = isOtaState ? 'OTA Modunu Kapat' : 'OTA Modunu Aç';
    remoteOtaButton.hidden = !isAdmin;
    remoteOtaButton.disabled = !isAdmin || remoteOtaPending ||
        (!isOtaState && (!isOnline || lastStatusData?.state === 'ALARM' || lastStatusData?.state === 'LOCKDOWN'));
}

function updateCardLearnButton() {
    if (!cardLearnButton) return;
    if (pendingLearnId) {
        cardLearnButton.disabled = true;
        return;
    }
    cardLearnButton.disabled = !isAdmin || !isOnline ||
        lastStatusData?.state === 'ALARM' || lastStatusData?.state === 'LOCKDOWN' ||
        lastStatusData?.state === 'OTA_UPDATE';
}

function updateDiagFetchButton() {
    if (!diagFetchButton) return;
    diagFetchButton.disabled = !isAdmin || !isOnline || diagPending ||
        lastStatusData?.state === 'OTA_UPDATE';
}

function updateDiagAdmin() {
    if (diagSection) diagSection.hidden = !isAdmin;
    if (navDiag) navDiag.hidden = !isAdmin;
    updateDiagFetchButton();
}

function attachDiagListener() {
    if (diagRef) diagRef.off();
    diagRef = db.ref('/safe_001/diag/log');
    diagRef.on('value', (snapshot) => {
        const entry = snapshot.val();
        if (!entry || typeof entry.text !== 'string') {
            if (diagOutput) diagOutput.textContent = 'Henüz sistem logu çekilmedi.';
            if (diagMeta) diagMeta.textContent = '—';
            return;
        }
        if (diagOutput) diagOutput.textContent = entry.text || '(Boş log)';
        if (diagMeta) {
            diagMeta.textContent = Number.isFinite(entry.at)
                ? new Date(entry.at).toLocaleString('tr-TR')
                : '—';
        }
        if (diagPending) {
            diagPending = false;
            if (diagStatus) diagStatus.textContent = 'Son seri monitör logları güncellendi.';
            updateDiagFetchButton();
        }
    }, (error) => {
        if (diagStatus) diagStatus.textContent = 'Sistem logları okunamadı (admin yetkisi gerekir).';
        console.error('Diag log okuma hatası:', error.code);
    });
}

if (diagFetchButton) {
    diagFetchButton.addEventListener('click', async () => {
        if (diagFetchButton.disabled || !isAdmin) return;
        const user = auth.currentUser;
        diagPending = true;
        updateDiagFetchButton();
        if (diagStatus) diagStatus.textContent = 'Cihazdan seri monitör logu isteniyor…';
        try {
            const [connected, offset] = await Promise.all([
                db.ref('.info/connected').once('value'),
                db.ref('.info/serverTimeOffset').once('value')
            ]);
            if (auth.currentUser !== user) return;
            if (connected.val() !== true || !Number.isFinite(offset.val())) {
                if (diagStatus) diagStatus.textContent = 'Firebase bağlantısı hazır değil.';
                diagPending = false;
                updateDiagFetchButton();
                return;
            }
            const issuedAt = Math.round(Date.now() + offset.val());
            await db.ref('/safe_001/control/diag').set(issuedAt);
            if (auth.currentUser === user) {
                if (diagStatus) diagStatus.textContent = 'İstek gönderildi, cihazın yanıtı bekleniyor…';
                showToast('Sistem logu istendi.', 'success');
            }
        } catch {
            if (auth.currentUser === user) {
                diagPending = false;
                if (diagStatus) diagStatus.textContent = 'Log isteği reddedildi.';
                showToast('Log isteği kabul edilmedi.', 'error');
                updateDiagFetchButton();
            }
        }
    });
}

if (diagClearButton) {
    diagClearButton.addEventListener('click', async () => {
        if (!isAdmin || !diagRef || typeof diagRef.remove !== 'function') return;
        try {
            await diagRef.remove();
            if (diagOutput) diagOutput.textContent = 'Henüz sistem logu çekilmedi.';
            if (diagMeta) diagMeta.textContent = '—';
            if (diagStatus) diagStatus.textContent = 'Sistem logu temizlendi.';
        } catch {
            if (diagStatus) diagStatus.textContent = 'Log temizleme reddedildi.';
        }
    });
}

remoteUnlockButton.addEventListener('click', async () => {
    if (remoteUnlockButton.disabled) return;
    const willLock = lastStatusData?.is_locked === false;
    const confirmed = await showConfirmModal({
        title: willLock ? 'Uzaktan Kasayı Kilitle' : 'Uzaktan Kilidi Aç',
        description: willLock
            ? 'SAFE-001 kilidi kapatılacak ve işlem olay kayıtlarına eklenecek.'
            : 'SAFE-001 kilidi açılacak; tekrar kilitlenene kadar açık kalacak ve işlem olay kayıtlarına eklenecek.',
        confirmLabel: willLock ? 'Kasayı Kilitle' : 'Kilidi Aç',
        danger: false
    });
    if (!confirmed) return;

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
            showToast('Firebase bağlantısı hazır değil.', 'error');
            return;
        }
        // Capture the time now so an SDK write delayed offline cannot become a fresh request.
        const issuedAt = Math.round(Date.now() + offset.val());
        await db.ref('/safe_001/control/unlock').set(issuedAt);
        if (auth.currentUser === user) {
            remoteUnlockStatus.textContent = 'İstek gönderildi. Sonucu olay kayıtlarından kontrol et.';
            showToast(willLock ? 'Kilit kapatma isteği gönderildi.' : 'Kilit açma isteği gönderildi.', 'success');
        }
    } catch {
        if (auth.currentUser === user) {
            remoteUnlockStatus.textContent = 'İstek kabul edilmedi. Birkaç saniye sonra tekrar deneyin.';
            showToast(willLock ? 'Kilit kapatma isteği reddedildi.' : 'Kilit açma isteği reddedildi.', 'error');
        }
    } finally {
        if (auth.currentUser === user) {
            remoteUnlockPending = false;
            updateRemoteUnlockButton();
        }
    }
});

if (remoteAlarmButton) {
    remoteAlarmButton.addEventListener('click', async () => {
        if (remoteAlarmButton.disabled) return;
        const confirmed = await showConfirmModal({
            title: 'Acil Durum Alarmı',
            description: 'Kasa alarmı uzaktan tetiklenecek ve kilit aktif erişimlere kapatılacak. Devam etmek istiyor musun?',
            confirmLabel: 'Alarmı Tetikle',
            danger: true
        });
        if (!confirmed) return;

        const user = auth.currentUser;
        remoteAlarmPending = true;
        updateRemoteAlarmButton();
        remoteUnlockStatus.textContent = 'Alarm komutu gönderiliyor…';
        try {
            const [connected, offset] = await Promise.all([
                db.ref('.info/connected').once('value'),
                db.ref('.info/serverTimeOffset').once('value')
            ]);
            if (auth.currentUser !== user) return;
            if (connected.val() !== true || !Number.isFinite(offset.val())) {
                remoteUnlockStatus.textContent = 'Firebase bağlantısı hazır değil.';
                showToast('Firebase bağlantısı hazır değil.', 'error');
                return;
            }
            const issuedAt = Math.round(Date.now() + offset.val());
            await db.ref('/safe_001/control/alarm').set(issuedAt);
            if (auth.currentUser === user) {
                remoteUnlockStatus.textContent = 'Alarm komutu gönderildi.';
                showToast('Alarm komutu cihaza iletildi.', 'success');
            }
        } catch {
            if (auth.currentUser === user) {
                remoteUnlockStatus.textContent = 'Alarm komutu reddedildi.';
                showToast('Alarm komutu kabul edilmedi.', 'error');
            }
        } finally {
            if (auth.currentUser === user) {
                remoteAlarmPending = false;
                updateRemoteAlarmButton();
            }
        }
    });
}

if (remoteOtaButton) {
    remoteOtaButton.addEventListener('click', async () => {
        if (remoteOtaButton.disabled) return;
        const closing = lastStatusData?.state === 'OTA_UPDATE';
        const confirmed = await showConfirmModal({
            title: closing ? 'OTA Güncelleme Modunu Kapat' : 'OTA Güncelleme Modunu Aç',
            description: closing
                ? 'OTA güncelleme modu kapatılacak ve cihaz kilitli halde normal çevrimiçi moda yeniden başlatılacak. Devam etmek istiyor musun?'
                : 'Cihaz OTA güncelleme moduna geçecek; çevrimdışı görünecek ve OWNER dahil tüm kart/kilit erişimi sen kapatana kadar kilitli kalacak. Devam etmek istiyor musun?',
            confirmLabel: closing ? 'OTA Modunu Kapat' : 'OTA Modunu Aç',
            danger: !closing
        });
        if (!confirmed) return;

        const user = auth.currentUser;
        remoteOtaPending = true;
        updateRemoteOtaButton();
        remoteUnlockStatus.textContent = closing ? 'OTA modu kapatılıyor…' : 'OTA modu açılıyor…';
        try {
            const connected = await db.ref('.info/connected').once('value');
            if (auth.currentUser !== user) return;
            if (connected.val() !== true) {
                remoteUnlockStatus.textContent = 'Firebase bağlantısı hazır değil.';
                showToast('Firebase bağlantısı hazır değil.', 'error');
                return;
            }
            await db.ref('/safe_001/control/ota').set(!closing);
            if (auth.currentUser === user) {
                remoteUnlockStatus.textContent = closing
                    ? 'OTA modu kapatma isteği gönderildi; cihaz yeniden başlatılıyor.'
                    : 'OTA modu istendi. Cihaz çevrimdışına geçince yüklemeyi başlatın.';
                showToast(closing ? 'OTA modu kapatılıyor.' : 'OTA modu açma isteği gönderildi.', 'success');
            }
        } catch {
            if (auth.currentUser === user) {
                remoteUnlockStatus.textContent = 'OTA komutu reddedildi.';
                showToast('OTA komutu kabul edilmedi.', 'error');
            }
        } finally {
            if (auth.currentUser === user) {
                remoteOtaPending = false;
                updateRemoteOtaButton();
            }
        }
    });
}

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
        showToast('Kart yakalandı: ' + learned.uid, 'success');
        if (learnedRef && typeof learnedRef.remove === 'function') {
            const rem = learnedRef.remove();
            if (rem && typeof rem.catch === 'function') rem.catch(() => {});
        }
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
            remove.className = 'btn btn--danger-ghost cards-list__remove';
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
        if (desired.has(slots[key]) && !assigned.has(slots[key])) assigned.add(slots[key]);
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
    if (!isAdmin) return;
    const label = managedCards[uid] ? `${managedCards[uid]} (${uid})` : uid;
    const confirmed = await showConfirmModal({
        title: 'Kartı Sil',
        description: `${label} kartı yetkili listesinden kaldırılacak. Bu işlem geri alınamaz.`,
        confirmLabel: 'Sil',
        danger: true
    });
    if (!confirmed) return;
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
        showToast('Kart silindi.', 'success');
    } catch {
        cardsStatus.textContent = 'Silme reddedildi (admin yetkisi gerekir).';
        showToast('Kart silme reddedildi.', 'error');
    }
}

cardForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (!isAdmin) return;
    const uid = cardUidInput.value.trim().toUpperCase();
    const name = cardNameInput.value.trim();
    if (!CARD_UID_PATTERN.test(uid)) {
        cardsStatus.textContent = 'UID 8, 14 veya 20 büyük hex karakter olmalı.';
        return;
    }
    if (!CARD_NAME_PATTERN.test(name) || /^(OWNER|KART-1|REMOTE)$/i.test(name)) {
        cardsStatus.textContent = 'Ad 1-24 karakter (harf, rakam, boşluk, _ . -) olmalı; OWNER, KART-1 ve REMOTE kullanılamaz.';
        return;
    }
    if (!(uid in managedCards) && Object.keys(managedCards).length >= MAX_MANAGED_CARDS) {
        cardsStatus.textContent = 'En fazla ' + MAX_MANAGED_CARDS + ' ek kart eklenebilir.';
        return;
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
        showToast('Kart kaydedildi: ' + name, 'success');
    } catch {
        cardsStatus.textContent = 'Kart kaydedilemedi. Listeyi ve yetkinizi kontrol edip tekrar deneyin.';
        showToast('Kart kaydedilemedi.', 'error');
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
            showToast('Firebase bağlantısı hazır değil.', 'error');
            return;
        }
        requestId = Math.round(Date.now() + offset.val());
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
            showToast('Öğrenme isteği reddedildi.', 'error');
        }
    } finally {
        if (auth.currentUser === user && !pendingLearnId) updateCardLearnButton();
    }
});

// --- LOCK DISPLAY ---
function setLock(locked, state) {
    const alertState = state === 'ALARM' || state === 'LOCKDOWN';
    if (locked !== true && locked !== false) {
        lockText.textContent = 'BİLİNMİYOR';
        lockBadge.textContent = 'BİLİNMİYOR';
        lockBadge.className = 'card__badge';
        lockSub.textContent = 'Güncel kilit komutu alınamadı';
        lockText.className = 'lock-display__text';
        lockRing.className = 'lock-ring unknown';
        svgLocked.style.display = 'none';
        svgUnlocked.style.display = 'none';
        if (svgUnknown) svgUnknown.style.display = 'block';
        return;
    }

    lockText.textContent = locked ? 'KİLİTLİ' : 'AÇIK';
    lockBadge.textContent = alertState ? state : (locked ? 'KİLİTLİ' : 'AÇIK');

    if (locked) {
        lockSub.textContent = 'Son sürgü komutu kilitli';
        lockText.className = alertState ? 'lock-display__text alarm' : 'lock-display__text locked';
        lockBadge.className = alertState ? 'card__badge alarm' : 'card__badge locked';
        lockRing.className = alertState ? 'lock-ring alarm' : 'lock-ring locked';
        svgLocked.style.display = 'block';
        svgUnlocked.style.display = 'none';
        if (svgUnknown) svgUnknown.style.display = 'none';
    } else {
        const openWarn = state === 'OPEN_WARNING';
        lockSub.textContent = openWarn ? 'Kilit açık unutuldu — lütfen kilitleyin' : 'Son sürgü komutu açık';
        lockText.className = openWarn ? 'lock-display__text warning' : 'lock-display__text unlocked';
        lockBadge.textContent = openWarn ? 'AÇIK UNUTULDU' : 'AÇIK';
        lockBadge.className = openWarn ? 'card__badge warning' : 'card__badge unlocked';
        lockRing.className = openWarn ? 'lock-ring warning' : 'lock-ring unlocked';
        svgLocked.style.display = 'none';
        svgUnlocked.style.display = 'block';
        if (svgUnknown) svgUnknown.style.display = 'none';
    }
}

// --- LOGS & FILTERING ---
function createSvgIcon(kind) {
    if (typeof document.createElementNS !== 'function') return null;
    const ns = 'http://www.w3.org/2000/svg';
    const svg = document.createElementNS(ns, 'svg');
    svg.setAttribute('viewBox', '0 0 24 24');
    svg.setAttribute('fill', 'none');
    svg.setAttribute('stroke', 'currentColor');
    svg.setAttribute('stroke-width', '1.9');
    svg.setAttribute('stroke-linecap', 'round');
    svg.setAttribute('stroke-linejoin', 'round');

    const path = document.createElementNS(ns, 'path');
    if (kind === 'authorized') {
        path.setAttribute('d', 'M20 6L9 17l-5-5');
    } else if (kind === 'remote') {
        path.setAttribute('d', 'M5 12.55a11 11 0 0 1 14.08 0M8.53 16.11a6 6 0 0 1 6.95 0M12 19.5h.01');
    } else if (kind === 'unauthorized') {
        path.setAttribute('d', 'M12 9v4M12 17h.01M10.29 3.86L1.82 18a2 2 0 0 0 1.71 3h16.94a2 2 0 0 0 1.71-3L13.71 3.86a2 2 0 0 0-3.42 0z');
    } else {
        path.setAttribute('d', 'M12 8v4l3 2M12 21a9 9 0 1 0 0-18 9 9 0 0 0 0 18z');
    }
    svg.appendChild(path);
    return svg;
}

function updateLogs(snapshot) {
    const items = [];
    snapshot.forEach(child => {
        const val = child.val();
        if (val) items.push(val);
    });
    items.reverse();
    latestLogs = items;

    if (items.length === 0) {
        lastMethodText.textContent = '—';
        lastTimeText.textContent = '—';
        renderLogs();
        return;
    }

    const latest = items[0];
    const mStr = latest.event === 'AUTHORIZED'
        ? formatAuthorizedMethod(latest.method).label
        : latest.event === 'UNAUTHORIZED' ? 'Yetkisiz Giriş' : (latest.method || '?');
    lastMethodText.textContent = mStr;
    lastTimeText.textContent = eventTimeText(latest, true);

    renderLogs();
}

function renderLogs() {
    logsContainer.replaceChildren();
    const filtered = latestLogs.filter(log => {
        if (activeLogFilter === 'authorized') return log.event === 'AUTHORIZED';
        if (activeLogFilter === 'unauthorized') return log.event === 'UNAUTHORIZED';
        return true;
    });

    if (filtered.length === 0) {
        const empty = document.createElement('div');
        empty.className = 'logs-empty';
        const p = document.createElement('p');
        p.textContent = latestLogs.length === 0 ? 'Henüz kayıt yok' : 'Bu filtreye uygun kayıt yok';
        empty.appendChild(p);
        logsContainer.appendChild(empty);
        logCount.textContent = latestLogs.length === 0 ? '0 kayıt' : `0 / ${latestLogs.length} kayıt`;
        return;
    }

    filtered.forEach(log => {
        let tagClass = 'log-item__method-tag--unknown';
        let avatarClass = 'log-item__avatar';
        let iconKind = 'unknown';
        let mTag = log.method || 'Bilinmiyor';

        if (log.event === 'AUTHORIZED') {
            const formatted = formatAuthorizedMethod(log.method);
            tagClass = formatted.tagClass;
            avatarClass = formatted.avatarClass;
            iconKind = formatted.iconKind;
            mTag = formatted.label;
        } else if (log.event === 'UNAUTHORIZED') {
            tagClass = 'log-item__method-tag--danger';
            avatarClass = 'log-item__avatar log-item__avatar--unauthorized';
            iconKind = 'unauthorized';
            mTag = 'Yetkisiz Giriş';
        }

        const hasPhoto = typeof log.photo_base64 === 'string' &&
            /^data:image\/jpeg;base64,[A-Za-z0-9+/=]+$/.test(log.photo_base64) &&
            log.photo_base64.length <= 150000;

        const item = document.createElement('div');
        item.className = 'log-item';

        if (hasPhoto) {
            const image = document.createElement('img');
            image.className = 'log-item__photo log-item__photo--clickable';
            image.src = log.photo_base64;
            image.alt = 'Erişim olayı fotoğrafı';
            image.title = 'Büyütmek için tıkla';
            item.appendChild(image);
        } else {
            const avatar = document.createElement('div');
            avatar.className = avatarClass;
            const icon = createSvgIcon(iconKind);
            if (icon) avatar.appendChild(icon);
            item.appendChild(avatar);
        }

        const info = document.createElement('div');
        info.className = 'log-item__info';
        const row = document.createElement('div');
        row.className = 'log-item__row';

        const time = document.createElement('span');
        time.className = 'log-item__time mono';
        time.textContent = eventTimeText(log, false);

        const method = document.createElement('span');
        method.className = `log-item__method-tag ${tagClass}`;
        method.textContent = String(mTag).slice(0, 64);
        row.append(time, method);
        info.appendChild(row);

        if (log.event === 'UNAUTHORIZED' && !hasPhoto) {
            const note = document.createElement('span');
            note.className = 'log-item__note';
            note.textContent = log.photo_error ? 'Fotoğraf: alınamadı' : 'Fotoğraf kaydı yok';
            info.appendChild(note);
        } else if (log.event === 'UNAUTHORIZED' && log.method && log.method !== 'UNKNOWN') {
            const note = document.createElement('span');
            note.className = 'log-item__note mono';
            note.textContent = String(log.method).slice(0, 32);
            info.appendChild(note);
        }

        item.appendChild(info);

        if (hasPhoto) {
            const hint = document.createElement('span');
            hint.className = 'log-item__photo-hint';
            hint.textContent = 'Fotoğraf';
            item.appendChild(hint);
        }

        logsContainer.appendChild(item);
    });

    logCount.textContent = activeLogFilter === 'all'
        ? latestLogs.length + ' kayıt'
        : `${filtered.length} / ${latestLogs.length} kayıt`;
}

if (logFilter) {
    logFilter.addEventListener('click', (e) => {
        const target = e.target;
        if (!target || !target.getAttribute) return;
        const filter = target.getAttribute('data-filter');
        if (!filter || filter === activeLogFilter) return;
        activeLogFilter = filter;
        if (typeof document.querySelectorAll === 'function') {
            document.querySelectorAll('.log-filter__btn').forEach(btn => {
                const active = btn.getAttribute('data-filter') === filter;
                if (active) btn.classList.add('log-filter__btn--active');
                else btn.classList.remove('log-filter__btn--active');
                btn.setAttribute('aria-selected', active ? 'true' : 'false');
            });
        }
        renderLogs();
    });
}

// Yetkili tekil kart: yeni firmware 'OWNER', eski kayıtlar 'KART-1' gönderir.
function isOwnerMethod(method) {
    return method === 'OWNER' || method === 'KART-1';
}

function formatAuthorizedMethod(method) {
    if (method === 'REMOTE') {
        return {
            label: 'Uzaktan Erişim',
            tagClass: 'log-item__method-tag--remote',
            avatarClass: 'log-item__avatar log-item__avatar--remote',
            iconKind: 'remote'
        };
    }
    if (method === 'REMOTE:LOCK') {
        return {
            label: 'Uzaktan Kilitleme',
            tagClass: 'log-item__method-tag--remote',
            avatarClass: 'log-item__avatar log-item__avatar--remote',
            iconKind: 'remote'
        };
    }
    if (typeof method === 'string' && method.startsWith('LOCK:')) {
        const card = method.slice(5) || '?';
        return {
            label: (isOwnerMethod(card) ? 'OWNER' : 'RFID: ' + card) + ' · Kilitledi',
            tagClass: 'log-item__method-tag--rfid',
            avatarClass: 'log-item__avatar log-item__avatar--authorized',
            iconKind: 'authorized'
        };
    }
    return {
        label: isOwnerMethod(method) ? 'OWNER' : 'RFID: ' + (method || '?'),
        tagClass: 'log-item__method-tag--rfid',
        avatarClass: 'log-item__avatar log-item__avatar--authorized',
        iconKind: 'authorized'
    };
}

function eventTimeText(log, includeDate) {
    if (!Number.isFinite(log.timestamp) || log.timestamp < 1000000000) return 'Olay saati bilinmiyor';
    const options = { hour: '2-digit', minute: '2-digit' };
    if (includeDate) Object.assign(options, { day: '2-digit', month: 'short' });
    return new Date(log.timestamp * 1000).toLocaleString('tr-TR', options);
}

// --- TOAST ---
function showToast(message, type) {
    if (!toastContainer) return;
    const toast = document.createElement('div');
    toast.className = type === 'error' ? 'toast toast--error'
        : type === 'success' ? 'toast toast--success'
        : 'toast';
    toast.textContent = String(message || '');
    toastContainer.appendChild(toast);
    setTimeout(() => {
        if (toast.remove) toast.remove();
    }, 3500);
}

function updateClock() {
    if (liveClock) liveClock.textContent = new Date().toLocaleTimeString('tr-TR');
}

function updateDate() {
    if (currentDate) {
        currentDate.textContent = new Date().toLocaleDateString('tr-TR', {
            weekday: 'long', year: 'numeric', month: 'long', day: 'numeric'
        });
    }
}

logsContainer.addEventListener('click', (e) => {
    const target = e.target;
    if (!target || target.tagName !== 'IMG') return;
    if (!String(target.className || '').includes('log-item__photo--clickable')) return;
    if (zoomedImage) zoomedImage.src = target.src;
    if (zoomedCaption) zoomedCaption.textContent = target.alt || 'Erişim olayı fotoğrafı';
    if (imageModalOverlay && imageModalOverlay.classList) imageModalOverlay.classList.add('active');
    if (imageModalOverlay && imageModalOverlay.setAttribute) imageModalOverlay.setAttribute('aria-hidden', 'false');
});
