<p align="center"><img src="assets/splash.jpg" width="640" alt="OUSWISFLIX"></p>

<h1 align="center">OUSWISFLIX</h1>

<p align="center" dir="rtl">تطبيق أندرويد TV لإضافات Stremio، بواجهة تلفزيونية بأسلوب منصات البث الحديثة، بالعربية والإنجليزية ومن اليمين لليسار.</p>

<p align="center"><em>An Android TV app for Stremio addons, with a streaming-TV style interface, in Arabic and English (right to left).</em></p>

## المصدر والترخيص

OUSWISFLIX مبني على **Stremio Origin for Android TV** (https://github.com/stremio-origin/androidtv)، وهو مشروع مفتوح المصدر بترخيص **GPL-3.0**. هذا المستودع نسخة معدّلة منه، ويُنشر بالترخيص نفسه: [LICENSE](LICENSE). التعديلات مسجّلة في سجل التغييرات (git) لهذا المستودع، ووصف المشروع الأصلي محفوظ في [docs/UPSTREAM-README.md](docs/UPSTREAM-README.md)، ومكوّنات الطرف الثالث وتراخيصها في [third_party/licenses/README.txt](third_party/licenses/README.txt).

OUSWISFLIX is a modified version of Stremio Origin for Android TV (GPL-3.0). It is distributed under the same licence, with its complete source in this repository.

- صفحة المصادر تدمج المصدر المكرر وتقرأ أسماء الملفات (الجودة والصوت واللغة والمنصة) بطريقة **AIOStreams** ‏(https://github.com/Viren070/AIOStreams، برخصة AGPL-3.0)، مكتوبة من جديد بلغة التطبيق بدون نسخ كودها.
- Stremio™ علامة تجارية لمالكها. OUSWISFLIX مستقل وغير تابع لـ Stremio ولا لـ Stremio Origin ولا معتمد منهما.
- Netflix™ علامة تجارية لمالكها. OUSWISFLIX غير تابع لـ Netflix، ولا يستخدم أي شعار أو خط أو صورة لها؛ أسلوب الواجهة مستوحى فقط من تصميم تطبيقات البث التلفزيونية.
- التطبيق يأتي فارغاً: يعمل بحساب Stremio الخاص بالمستخدم وإضافاته، ويشغّل فقط الروابط التي تعيدها تلك الإضافات.

## الخصوصية

- لا يرسل OUSWISFLIX تقارير يومية ولا تقارير أعطال إلى أي خادم: هذه الخاصية في الأصل معطّلة نهائياً في هذا البناء (لا يُعطى البناء أي عنوان لها).
- تسجيل الدخول يذهب مباشرة إلى Stremio، والحساب يبقى على جهاز التلفاز.

## التوافق

ملف تثبيت واحد يضم مكتبات 64-bit (arm64-v8a) و32-bit (armeabi-v7a)، وأندرويد يختار المناسب لجهازه. الحد الأدنى Android 5.0. الجهاز المستهدف في الاختبار: MECOOL KM2 Plus Deluxe (Android TV 14، أندرويد 32-bit).

## البناء

يُبنى آلياً على GitHub Actions من الملف [.github/workflows/build.yml](.github/workflows/build.yml) عبر [tools/ouswisflix/ci-build.sh](tools/ouswisflix/ci-build.sh)، ويُختبر التثبيت والتشغيل والتنقل بالريموت على محاكٍ عبر [tools/ouswisflix/emu-test.sh](tools/ouswisflix/emu-test.sh).

## المفاتيح

كل المفاتيح محفوظة في أسرار المستودع، ولا يُكتب أي منها في الكود ولا يظهر في السجلات. هذه أسماؤها فقط:

- التوقيع: `RELEASE_KEYSTORE_BASE64` و`RELEASE_KEYSTORE_PASS`، واختيارياً `RELEASE_KEY_ALIAS` و`RELEASE_KEY_PASS`.
- معلومات الأعمال وصورها: `TMDB_API_KEY` و`FANART_API_KEY`.
- Trakt: `TRAKT_CLIENT_ID`.
- الترجمة الآلية بالذكاء الاصطناعي، بالترتيب: `GEMINI_API_KEY` ثم `GROQ_API_KEY` ثم `OPENROUTER_API_KEY` (النماذج المجانية فقط). مفتاح DeepSeek لا يُدمج في التطبيق أبداً، ويُضاف من صفحة الجوال فقط.
- مصادر الترجمات: `SUBDL_API_KEY` و`SUBSOURCE_API_KEY`.
- قفل التورنت: `TORRENT_PIN` (لا يدخل التطبيق إلا مُشفّراً بملح).

كل المفاتيح اختيارية ما عدا مفاتيح التوقيع.

## TMDB

هذا التطبيق يستخدم واجهة TMDB، وغير معتمد منها.

This product uses the TMDB API but is not endorsed or certified by TMDB.

## شكر

ما ورد في قسم Credits من المشروع الأصلي يبقى قائماً هنا: Interface Sounds من Kenney (CC0)، وliquid-glass-react من rdev، وNuvio Engine (GPL-3.0)، وTwemoji (CC-BY 4.0)، وAndroidX Media3 (Apache-2.0) مع مفكك صوت FFmpeg من Jellyfin.
