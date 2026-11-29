# What is implemented (and how it was verified)

| Feature | State | Verified |
|---|---|---|
| File transfer: accept/decline, SHA-256, speed/ETA, safe paths | done | unit + loopback + mock peers (Linux) |
| File encryption AES-256-GCM per transfer | done | unit + loopback; NOT two real PCs |
| Resume of interrupted transfers | done: a dropped connection keeps `<name>.manara-part`; re-sending the same file continues from it (needs the SHA-256 option, i.e. a MANARA peer). Cancelling or quitting removes the partial. | unit tests (cut + resume, wrong partial rejected, encrypted) + mock peers |
| Single window: people list + chats + rooms + public chat | done | offscreen screenshots (Linux) |
| Unread badges, file-offer toast, mute per contact | done | screenshots / unit |
| Paste image or copied files into a chat | done | built; not exercised with a real clipboard |
| History: search, export to .txt | done | screenshots |
| Diagnostics report (Help menu) | done | built |
| Arabic (default) / English; light / dark | done | screenshots |
| Image thumbnails inside the chat | NOT done | |
| Transfer queue, pause, priorities | NOT done (transfers already run in parallel) | |
| Optional peer-address check | done, off by default | not on real networks |
| Real LAN speed | NOT measured | needs two PCs (docs/TEST_TWO_PCS.md) |

## بطاقة الملف في المحادثة (جديد)
- شريط تقدّم برتقالي حي مع النسبة وزر إلغاء أثناء النقل (يتحدّث مع رسائل التقدّم، أي تقريباً كل ثانية).
- معاينة مصغّرة للصور (png/jpg/gif/bmp/webp حتى 15MB) بعد اكتمال الاستلام، أو عند الإرسال.
- لم يُنفَّذ: إيقاف مؤقت/طابور النقل، ونافذة البث ما زالت منفصلة.
