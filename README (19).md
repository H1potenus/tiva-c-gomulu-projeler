# LCD Sürücüsü (HD44780, 4-bit) — Ödev 1

16x2 karakter LCD'yi hiçbir hazır kütüphane kullanmadan, sadece GPIO ile süren sürücü.
Açılışta iki satır yazı gösterir, ardından imleci yanıp sönen kayan bir yazıya geçer.

## Neler var?

| Fonksiyon | Görevi |
|---|---|
| `LCD_Baslat()` | Datasheet'teki başlatma sırası: 3 × `0x30` → `0x20` (4-bit mod) → `0x28`, `0x0C`, `0x06`, `0x01` |
| `LCD_Yarim()` | Üst 4 biti PB4–PB7'ye yazar ve `E` pinine darbe verir |
| `LCD_Komut()` / `LCD_Karakter()` | `RS` pinini ayarlayıp 8 biti iki parça hâlinde gönderir |
| `LCD_Git(satir, sutun)` | DDRAM adresi: 1. satır `0x80`, 2. satır `0xC0` |
| `LCD_Yazi()` | Pointer ile string yazdırır |

- Veri pinleri PB4–PB7'ye denk geldiği için üst 4 bit **kaydırmadan** doğrudan porta yazılabiliyor.
- `0x18` komutu ile tüm ekran sola kaydırılarak kayan yazı efekti elde ediliyor.
