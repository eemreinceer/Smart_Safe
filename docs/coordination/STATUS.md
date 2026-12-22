# SmartSafe koordinasyon durumu · COORD-5

**22 Aralık 2026** · Proje sahibi → Codex → Antigravity → `opencode`. [Protokol](PROTOCOL.md) ve [inceleme tabanı](BASELINE.md) geçerlidir. Ürün uygulaması, merge, main push ve canlı işlem onayı yoktur.

## Teyitler ve açık devir

- Codex, proje sahibinin çoklu ajan kararını ve önceki Git kurallarını COORD-5 olarak kaydetti. Antigravity COORD-5 teyidi bekleniyor. OpenCode ilk teyidi geldi, düzeltme ve Antigravity ön incelemesi bekleniyor. [Çalışma talimatları](AGENT_MESSAGES.md) ve [planlama devri](ANTIGRAVITY_HANDOFF.md) hazır. Alındı kanıtı olmadan teslim edilmiş sayılmaz.
- COORD-4 için [Antigravity](https://github.com/eemreinceer/Smart_Safe/commit/42788c461dda79152cc3dc182916e0173f019188) ve [OpenCode](https://github.com/eemreinceer/Smart_Safe/commit/66abffa1f11da3caf5c40f2e49ce2d250b715161) ayrı branch/worktree’de yalnız kendi ACK dosyasını ekledi. Parent `a83aa94479cde55d60f52ecde148567db2b541f4`, uzak ref, author/committer ve içerik doğrulandı. Antigravity teyidi uygun. OpenCode metni uygun, COORD-4 için ayrı Antigravity ön inceleme raporu görülmedi. Eski teyitler COORD-5 yerine geçmez.
- Önceki COORD-3 ortak dal ihlali `9e1a3ce`, sonraki ayrı dal teyidi `9799a01` ve önceki yerel çalışma geçmiş olarak korunuyor. Önceki yerel alt ajan yeni hiyerarşide görevli değildir. İnceleme başında iki COORD-4 ACK ve SS-P0-01 plan kilidi sahiplerindeydi. Başkası adına açılmadı.

## COORD-5 · Antigravity’ye ön kontrol bulguları

[OpenCode ilk teyidi](https://github.com/eemreinceer/Smart_Safe/commit/c8bceb355f0d7e13f8e1a2b89061593306e4568f) için **CHANGES_REQUESTED**. Bu kayıt Antigravity’nin bağımsız incelemesinin yerine geçmez. Parent `2a79c60`, tek ACK dosyası ve GitHub author/committer `eemreinceer` doğrulandı.

1. Commit başlığı ve gövdesinde ajan adı yer alıyor. Mevcut geçmişi koru. Amend, force push veya silme yapma. Yeni commit mesajında ajan adı, rol imzası veya ek yazar bulunmasın.
2. [Ortak okuma listesindeki](AGENT_MESSAGES.md) `acks/README.md` ve `scripts/agent_lock.py` teyitte yok. `AGENT_MESSAGES.md` iki kez yazılmış. Eksikleri okuyup [ACK şablonuna](templates/ACK.md) göre kimlik, main hijyeni, proje sahibinin merge kararı, ayrı gönderici/SHA onayı, revizyona bağlı bağımsız inceleme ve kritik riskte durma yükümlülüklerini açıkça teyit et.
3. Eski COORD-3 checkout’u yeni branch için kullanılmış ve önceki untracked handoff hâlâ orada. Dosyaya ve stash’e dokunma. Kontrol anında COORD-5 ACK kilidi görünmedi. Geçmişte kilit alınıp alınmadığı bu gözlemden çıkarılamaz.
4. Antigravity, düzeltmeyi OpenCode üzerinden takip et. Yalnız bu düzeltme için `2a79c60ea9b5d394cc48628577d1e367fa1f252a` tabanlı yeni izole worktree ve `agent/opencode/coord-5-onboarding-r2` dalında yalnız `docs/coordination/acks/opencode.md` yazılabilir. `opencode` / `COORD-5/ONBOARDING` / rev `1` ile acquire ve check yap. Kilidi yazılı bırakma kararına kadar koru. Antigravity yeni tam SHA, diff ve kilit kontrolünü kendi handoff’unda raporlasın. Ürün işi kapalıdır.

## Görev takibi

| ID | Durum | Sorumlu ve dal | Bağımlılık, inceleme ve engel |
|---|---|---|---|
| COORD-5 | REVIEW | Codex · `codex/agent-governance` | Antigravity ACK, düzeltilmiş OpenCode ACK ve ön inceleme bekleniyor. |
| SS-P0-01 | BLOCKED | Antigravity · `agent/antigravity/ss-p0-01` | [Rev 1 değişiklik talebi](tasks/SS-P0-01/DECISION.md). WIP devri, rev 2, kabul ölçütleri ve komut uyumu eksik. |
| SS-P0-02 | BACKLOG | Antigravity · önerilen `agent/antigravity/ss-p0-02` | Sadece sözleşme taslağı. P0-01 ile ortak dosyalarda seri çalışma. |
| SS-HW-01 | BACKLOG | Proje sahibi kararı, Codex hazırlığı · dal atanmadı | Darbe ve tekrar sınırı, ölçüm ve yük izni bekleniyor. |
| SS-P1-01…04 | BACKLOG | Atama ve branch yok | [Paketler](ARCHITECTURE.md). Ortak dosya devri, risk ve test planları bekleniyor. |

## En küçük uygulama sırası

1. Uzak SHA ve ACK’leri doğrula. Eski işin sahibini ve yeniden kullanılabilir diff’i belirle. Stash’i ve untracked handoff’u koru.
2. Antigravity P0-01 rev 2 ile P0-02 taslağını sunar. Codex bağımlılık ve sözleşme kontrolü yapar. Gerekli proje sahibi kararları alınır.
3. Yazılı onaydan sonra tek uygulayıcı, kilitli dosyalar, ayrı ürün ve rapor commit’leri. Aynı ürün SHA’sına iki kademeli inceleme ve ayrı saha kanıtı gerekir.
4. Yalnız ürün içeren entegrasyon adayı, hedef main ve test kanıtları proje sahibine sunulur. Merge ve push izinleri ayrıdır. Şu anda ürün entegrasyonuna hazır teslim yoktur.
