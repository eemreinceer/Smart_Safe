# COORD-5 çalışma talimatları

## İlk katılım ve protokol revizyonunda ortak okuma

Repo kökünde uzak koordinasyon dalını yenile. Dal ucunu durum ve kararlar için, politika dosyalarını değiştiren son commit’i teyit için kullan. Komut başarısızsa veya boş sonuç verirse yerel eski SHA ile ilerleme.

```bash
git fetch origin refs/heads/codex/agent-governance:refs/remotes/origin/codex/agent-governance &&
git log -1 --first-parent --format=%H origin/codex/agent-governance -- \
  AGENTS.md scripts/agent_lock.py ':(glob)docs/coordination/*.md' \
  ':(exclude)docs/coordination/STATUS.md' docs/coordination/templates/ \
  docs/coordination/acks/README.md docs/coordination/tasks/README.md
```

Kabul edilmiş onboarding ACK’i tarihsel rol ve okuma kanıtıdır. Aynı politika SHA’sında geçerlidir. Yalnız durum, görev kararı veya teslim değiştiğinde yeni görev koşullarını oku. Politika SHA’sı ilerlediyse önceki teyidin aynı dal geçmişinde olduğunu doğrula ve değişen kuralları oku. Aynı COORD sürümü ve yetki sınırları korunuyorsa ajan kendi sözleriyle yeni tam SHA ve uygulayacağı değişikliği teyit eder; Codex alındıyı mevcut durum kaydında kaynakla ilişkilendirir. Rol, yetki, protokol sürümü değişmişse veya geçerli önceki ACK bulunamıyorsa [onboarding yönergesi](ACKNOWLEDGEMENTS.md) uygulanır.

- [AGENTS.md](../../AGENTS.md), [protokol](PROTOCOL.md), [mimari](ARCHITECTURE.md), [hijyen](REPOSITORY_HYGIENE.md)
- [Durum](STATUS.md), [taban ve kanıtlar](BASELINE.md), [devir](ANTIGRAVITY_HANDOFF.md), [SS-P0-01 kararı](tasks/SS-P0-01/DECISION.md)
- [Teyit](ACKNOWLEDGEMENTS.md), [ACK dizini](acks/README.md), [görev dizini](tasks/README.md), [kilit aracı](../../scripts/agent_lock.py)
- [ACK](templates/ACK.md), [plan](templates/PLAN.md), [karar](templates/DECISION.md), [handoff ve inceleme](templates/HANDOFF.md)

## Sonraki görevlerin iletimi

Aktif görev ve açık koşullar için [durum kaydını](STATUS.md), yetki için ilgili görev kararını kullan. Her iletide görev/revizyon, amaç, sınır, başarı kriteri ve başvurulacak SHA veya yolu belirt. Tamamlanmış onboarding talimatlarını yeni göreve taşıma.

- **Codex → Antigravity.** Mimari kararı, bağımlılığı ve gerekiyorsa kritik bağımsız doğrulama konusunu ilet.
- **Antigravity → OpenCode.** Onaylı kapsamı ve kabul kriterini ilet. OpenCode yalnız kendisine atanmış ve kilitlenmiş dosyalarda çalışır.
- **OpenCode → Antigravity → Codex.** [Handoff şablonunu](templates/HANDOFF.md) kullan. Uygulayıcı sonucu kanıta bağlar. Reviewer bağımsız kontrolünü, açık bulguları ve karar önerisini ekler. Yetki ve yükseltme kuralları [protokoldedir](PROTOCOL.md).
