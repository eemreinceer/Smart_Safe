(function () {
    try {
        var saved = localStorage.getItem('smartsafe-theme');
        if (saved === 'dark' || saved === 'light') {
            document.documentElement.setAttribute('data-theme', saved);
        }
    } catch (e) {}
})();
