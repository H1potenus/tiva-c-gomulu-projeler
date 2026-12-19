# UART Saat Senkronizasyon Protokolü — Ödev 4

Kart, bilgisayardan seri port üzerinden saati alır, LCD'de gösterir ve Timer0 kesmesiyle kendi kendine ilerletir.
Bilgisayar istediği an kartın saatini sorgulayabilir veya LCD'ye mesaj yazdırabilir.

**UART0 · 9600 baud · 8N1** (LaunchPad'in USB sanal COM portu, PA0/PA1)

## Protokol

| Yön | Paket | Anlamı |
|---|---|---|
| PC → Kart | `#14:30:00\n` | Saati ayarla |
| PC → Kart | `$Merhaba\n` | LCD 2. satıra yazı yaz (en fazla 16 karakter) |
| PC → Kart | `?` | Kartın saatini sor |
| PC → Kart | `!` | PC bağlantıyı kapatıyor |
| Kart → PC | `HAZIR` | Kart açıldı |
| Kart → PC | `OK` / `ERR` | Komut kabul edildi / hatalı paket |
| Kart → PC | `T=14:30:05` | `?` sorgusunun cevabı |
| Kart → PC | `YOK` | Saat henüz ayarlanmadı |

## Öne çıkanlar

- **Durum makinesi ile paket ayrıştırma:** `#` ve `$` başlangıç karakterleri paket tipini seçer, `\n` paketi bitirir; aradaki karakterler tampona alınır.
- **Giriş doğrulama:** Uzunluk (8 karakter), `:` konumları, rakam kontrolü ve aralık (`SS ≤ 23`, `DD ≤ 59`) kontrol edilir; hatalı pakette `ERR` döner.
- **Taşma koruması:** 16 karakterden uzun paket reddedilir.
- **Kesme + ana döngü:** Saat Timer0 kesmesiyle ilerler, UART ana döngüde yoklanır (polling); ikisi birbirini bloklamaz.

## Deneme

Herhangi bir seri terminal (PuTTY, Tera Term, Arduino Serial Monitor) ile 9600 baud'da bağlanıp `#12:00:00` gönderin.
