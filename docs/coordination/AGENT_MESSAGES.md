# COORD-5 çalışma talimatları

## İlk katılım ve protokol revizyonunda ortak okuma

Her iki ajan da `origin/codex/agent-governance` üzerindeki yayımlanmış COORD-5 politika commit’ini tam SHA ile doğrular. İlk yayımdan sonra bu SHA’yı bulmak için `git log -1 --format=%H --grep='^docs: define COORD-5 review and integration rules$' origin/codex/agent-governance` kullan. Uzak ref’i yenile, boş sonuç veya yeni protokol varsa dur. Güncel karar ve durumu ayrıca oku.

- [AGENTS.md](../../AGENTS.md), [protokol](PROTOCOL.md), [mimari](ARCHITECTURE.md), [hijyen](REPOSITORY_HYGIENE.md)
- [Durum](STATUS.md), [taban ve kanıtlar](BASELINE.md), [devir](ANTIGRAVITY_HANDOFF.md), [SS-P0-01 kararı](tasks/SS-P0-01/DECISION.md)
- [Teyit](ACKNOWLEDGEMENTS.md), [ACK dizini](acks/README.md), [görev dizini](tasks/README.md), [kilit aracı](../../scripts/agent_lock.py)
- [ACK](templates/ACK.md), [plan](templates/PLAN.md), [karar](templates/DECISION.md), [handoff ve inceleme](templates/HANDOFF.md)

## Sonraki görevlerin iletimi

Aktif görev ve açık koşullar için [durum kaydını](STATUS.md), yetki için ilgili görev kararını kullan. Her iletide görev/revizyon, amaç, sınır, başarı kriteri ve başvurulacak SHA veya yolu belirt. Tamamlanmış onboarding talimatlarını yeni göreve taşıma.

- **Codex → Antigravity.** Mimari kararı, bağımlılığı ve gerekiyorsa kritik bağımsız doğrulama konusunu ilet.
- **Antigravity → OpenCode.** Onaylı kapsamı ve kabul kriterini ilet. OpenCode yalnız kendisine atanmış ve kilitlenmiş dosyalarda çalışır.
- **OpenCode → Antigravity → Codex.** [Handoff şablonunu](templates/HANDOFF.md) kullan. Uygulayıcı sonucu kanıta bağlar. Reviewer bağımsız kontrolünü, açık bulguları ve karar önerisini ekler. Yetki ve yükseltme kuralları [protokoldedir](PROTOCOL.md).
