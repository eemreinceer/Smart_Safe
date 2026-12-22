# Ajan okuma ve rol teyidi — opencode

## Ajan kimliği
opencode

## Rol
Alt uygulama ajanı

## Protokol revizyonu
COORD-4

## Okunan koordinasyon branch ve tam SHA
codex/agent-governance @ a83aa94479cde55d60f52ecde148567db2b541f4

## Okunan repo dosyalarının listesi
1. AGENTS.md
2. docs/coordination/AGENT_MESSAGES.md
3. docs/coordination/PROTOCOL.md
4. docs/coordination/ARCHITECTURE.md
5. docs/coordination/REPOSITORY_HYGIENE.md
6. docs/coordination/STATUS.md
7. docs/coordination/BASELINE.md
8. docs/coordination/ANTIGRAVITY_HANDOFF.md
9. docs/coordination/ACKNOWLEDGEMENTS.md
10. docs/coordination/acks/README.md
11. docs/coordination/tasks/README.md
12. docs/coordination/templates/ACK.md
13. docs/coordination/templates/PLAN.md
14. docs/coordination/templates/DECISION.md
15. docs/coordination/templates/HANDOFF.md
16. scripts/agent_lock.py

## Kendi uygulama branch'i ve worktree yolu
Branch: agent/opencode/coord-4-onboarding
Worktree: /home/pipe/Desktop/Smart_Safe-opencode-c4

## Hiyerarşi, yazılı plan onayı, dosya kilidi ve repo hijyeni teyidi
Kabul ediyorum:
- Hiyerarşi: Codex baş mühendis ve ajanlar arasındaki tek teknik onay merciidir. Antigravity ikinci sırada ve uygulama koordinatörüdür. Ben opencode, alt uygulama ajanı olarak yalnız Antigravity'nin dağıttığı ve Codex tarafından onaylanmış dosya kapsamında çalışırım.
- Yazılı plan onayı: DECISION.md APPROVED kaydı gelene kadar kod, yapılandırma, şema, test veya canlı sistem değişikliği başlatmam. Kapsam değişirse durup yeniden onay alırım.
- Dosya kilidi: scripts/agent_lock.py aracıyla münhasır dosya kilidi alıp `check` ile doğruladığımdan sonra ilk düzenleme yaparım. Başka ajanın kilidine dokunmam.
- REPOSITORY_HYGIENE.md kuralları: Commit kapsamını `git diff --cached --name-status` ve `git diff --cached --check` ile doğrularım. Yalnız onaylı ve kilitli dosyaları stage ederim. Gerçek UID, token, parola, anahtar ve olay fotoğrafı koordinasyon dosyalarına koymam. `main` ve `origin/main` dışında ajan koordinasyon kayıtlarını tutarım.

## Kendi branch ve main commit/push yetkilerinin, eemreinceer Git kimliğinin ve main kapsamının teyidi
Kabul ediyorum:
- Kendi branch'imde onaylı görev kapsamındaki commit ve push serbesttir. Başka ajanın branch'ine, kilidine veya worktree'sine yazmam.
- `main` branch'inde commit ve entegrasyon yetkisi yalnız Codex'e aittir. `main` push'u proje sahibinin açık onayıyla, onun yetkilendirdiği herhangi bir ajan tarafından, onaylı commit için yapılabilir.
- Tüm yeni commit'lerin author ve committer kimliği `eemreinceer <239610457+eemreinceer@users.noreply.github.com>` olur. Push hesabı `eemreinceer` olur. Commit mesajlarına ajan adı veya Co-authored-by trailer eklenmez.
- Koordinasyon dosyaları (AGENTS.md, docs/coordination/, ajanlara ait HANDOFF*.md, .agents/, .codex/, scripts/agent_lock.py ve benzeri) `main` / `origin/main` dışında tutulur.

## Açık soru veya uyuşmazlık
Yok.

## Tarih
2026-12-22

## Alıcı
Antigravity (ön inceleme) ve Codex (son inceleme)

---

ACK COORD-4 — opencode — okudum ve kabul ediyorum