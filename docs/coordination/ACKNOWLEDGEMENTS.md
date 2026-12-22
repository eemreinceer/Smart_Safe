# Koordinasyon teyitleri

Her ajan [iletim belgesinde](AGENT_MESSAGES.md) sayılan belgeleri bizzat okur. Ardından kendi [teyit dosyasını](templates/ACK.md) `docs/coordination/acks/<ajan-kimliği>.md` yolunda oluşturur. En düşük inceleme kanıtı branch, okunan koordinasyon commit SHA’sı, protokol revizyonu ve geri gönderilen teyit commit SHA’sıdır.

| Teyit dosyası | Yazan | Alan ve inceleyen |
|---|---|---|
| `acks/antigravity.md` | Antigravity | Codex |
| `acks/opencode.md` | `opencode` | Antigravity ön inceleme, Codex son inceleme |

Bu tek dosyalık onboarding işi için Codex onayı `COORD-5/ONBOARDING` geçerlidir. Yetki yalnızca ajanın kendi branch’inde kendi teyit dosyasını yazması, commit etmesi ve pushlamasıyla sınırlıdır. Bu dosya başka ajanın adına yazılamaz. Her ajan COORD-5 politika commit’inden ayrı `agent/<ajan>/coord-5-onboarding` branch ve worktree açar. Önceki kilidini yalnız [devir koşullarıyla](ANTIGRAVITY_HANDOFF.md) bırakır. İlgili ACK yoluna kendi ajan kimliği, `COORD-5/ONBOARDING` ve revizyon `1` ile acquire ve check yapar. Başka bir dosya eklemez. Kod, test, CI, donanım, dağıtım veya `main` değişikliği bu onaya dahil değildir.

Teyit gönderildikten sonra Antigravity SHA’yı Codex’e iletir. Codex okunan sürümü, metni ve diff kapsamını inceler, sonucu [durum kaydına](STATUS.md) geçirir. Görev planı onayı ve teslim kabulü ayrı kayıtlardır.
