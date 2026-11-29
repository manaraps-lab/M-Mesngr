# Finding people on several subnets / VLANs

Inside one subnet MANARA needs no setup: it announces itself by multicast and broadcast, and also sends direct
announcements to every address of its own subnet (/22 to /30).

Broadcast and multicast do not cross a router. For people in other subnets list those subnets, one per line, in a
file called `networks.txt` (lines starting with `#` are comments):

```
# Accounting
192.168.20.0/24
# Warehouse
10.0.5.0/24
```

Put the file either next to `lmc.exe` or in the per-user folder shown in *Help -> Save Diagnostics Report*
(no administrator rights needed there). Restart MANARA. Every device that lists the other's subnet will find it.
List the same subnets on every device (or in the installer folder you distribute).

Limits: ranges from /16 to /30; at most 2048 addresses in total. The router/firewall (e.g. MikroTik) must allow
UDP and TCP between the subnets on the MANARA ports; otherwise nothing can be found whatever the program does.
Not yet tested on a real multi-subnet network.

## الاكتشاف التلقائي بدون أي إعدادات (جديد)

لا يحتاج أي جهاز ولا الراوتر إلى أي إعداد. يرسل البرنامج إعلانه تلقائياً وببطء (حوالي 800 حزمة/ثانية) إلى أجهزة:
1. شبكته المحلية.
2. الشبكات الفرعية التي رأى منها أجهزة سابقاً (تُحفظ تلقائياً).
3. العناوين الافتراضية الشائعة للراوترات (192.168.88.x و192.168.0.x و192.168.1.x و10.0.0.x ...).
4. كل الكتل الخاصة (192.168.0.0/16 و10.0.0.0/16 و172.16.0.0/16 ونطاق /16 الخاص بالجهاز) عند التشغيل ثم كل ~20 دقيقة.

الزمن المتوقع: ثوانٍ للشبكة المحلية والشبكات الشائعة، وحتى بضع دقائق للنطاقات غير المعتادة.

### شروط لا يستطيع البرنامج تجاوزها
- يجب أن يسمح الميكروتك بمرور UDP وTCP بين الشبكات (التوجيه الافتراضي يسمح غالباً، إلا إذا وُجدت قواعد Firewall بين الشبكات).
- جدار ويندوز: قاعدة المثبّت تخص ملف الشبكة "Private" فقط؛ إن عُدّت الشبكة "Public" فسيُحجب الوارد.
- قد تعدّ أنظمة كشف التسلل المسح الواسع "مسح منافذ".
- لم يُختبر على شبكة حقيقية متعددة النطاقات بعد؛ استعمل «تشخيص» لمعرفة الشبكات المكتشفة.

## شبكة فيها كابل + Wi-Fi عبر hotspot (جديد)

تعمل هذه الحالات تلقائياً بلا إعداد:
- **اتجاه واحد مسموح:** إن كان جهاز الـWi-Fi يستطيع الوصول إلى أجهزة الكابل لكن العكس محجوب، يردّ جهاز الكابل على حزمة الاكتشاف إلى عنوان ومنفذ مرسلها مباشرة (يسمح الراوتر بهذا الرد لأنه جزء من اتصال فتحه الطرف الآخر). بعدها يفتح جهاز الـWi-Fi اتصال الرسائل، ويُستعمل نفسه للاتجاهين.
- **الملفات:** إن لم يستطع المرسل الوصول إلى المستلم، يتصل المستلم بالمرسل بعد 3 ثوانٍ ويستلم الملف عبر ذلك الاتصال (connect-back).

### ما لا يستطيع أي برنامج تجاوزه
إن كان الراوتر يحجب الحركة بين شبكة الـhotspot وشبكة الكابل **في الاتجاهين** (قاعدة forward تُسقط الحزم، أو عزل بين العملاء)، فلا يمكن لجهازين الاتصال دون السماح بذلك في الراوتر مرة واحدة. لتحقق: من جهاز كابل نفّذ `ping` إلى عنوان جهاز Wi-Fi والعكس.
