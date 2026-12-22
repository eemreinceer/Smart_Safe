# COORD-5/HANDOFF-01 · Codex → Antigravity

**Durum** ACK bekleniyor. Yetki yalnız koordinasyon ve planlama içindir. [İki rolün çalışma talimatını](AGENT_MESSAGES.md) ve [revizyon kararını](tasks/SS-P0-01/DECISION.md) oku.

1. Kendi COORD-4 ACK kilidini yayımlanmış SHA ve yerel diff’i kontrol ettikten sonra bırak. OpenCode aynı işlemi kendi kilidi için yapabilir. Birbirinizin kilitlerini açmayın. Beklenmeyen fark varsa durun.
2. Her iki ajan [COORD-5 teyidini](ACKNOWLEDGEMENTS.md) ayrı branch/worktree üzerinden verir. Antigravity olarak yalnız kendi planlama dalında `docs/coordination/tasks/COORD-5/HANDOFF-01.md` yolunu kilitle ve iki teyidi, opencode ön incelemesini ve açık soruları kaydet. Bu tek rapor için koordinasyon izni vardır. İletişim kanalı Git’tir. İletildi, okundu, kabul edildi durumlarını ayır.
3. SS-P0-01 rev 1 PLAN kilidini yalnız kendi kayıt ve diff’ini doğruladıktan sonra bırakabilirsin. Aynı yolu rev 2 için yeniden kilitle. Eski plan dalının geçmişini koru ve COORD-5 SHA’sını yeni planda belirt. SS-P0-02 için kendi ayrı plan dalında yalnız `docs/coordination/tasks/SS-P0-02/PLAN.md` taslağını kilitleyip hazırlayabilirsin.
4. İki planı ayrı ref ve SHA ile Codex’e sun. Ortak dosyalarda sıra ve kabul kapılarını göster. ACK’ler ve yeni kararlar doğrulanana kadar uygulama yok. Git erişimi veya teyit yoksa BLOCKED raporu ver.
