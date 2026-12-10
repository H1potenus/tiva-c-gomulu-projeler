# Buton Debounce ile LED Yanıp Sönme Hızı

Kart üzerindeki iki buton ile kırmızı LED'in yanıp sönme süresi değiştirilir.

| Buton | Pin | Etki |
|---|---|---|
| SW1 | PF4 | süre **+100 ms** (en fazla 2000 ms) |
| SW2 | PF0 | süre **−100 ms** (en az 100 ms) |

## Öne çıkanlar

- **PF0 kilidi:** PF0 bir NMI pini olduğu için önce `GPIO_O_LOCK` / `GPIO_O_CR` kayıtlarıyla kilidi açılıyor.
- **Dahili pull-up:** Butonlar `GPIO_PIN_TYPE_STD_WPU` ile ek direnç olmadan bağlanıyor (basılı = 0).
- **Bloklamayan debounce:** Butonlar her 10 ms'de bir okunur; iki ardışık okuma aynıysa değer *kararlı* kabul edilir.
  Basılma anı, `onceki & ~simdi` ile **kenar** olarak bulunur. Böylece buton basılı tutulsa bile süre sadece bir kez değişir
  ve LED'in zamanlaması hiç durmaz.

```c
uint32_t simdi = GPIOPinRead(GPIO_PORTF_BASE, SW1 | SW2);
if (simdi == ham_onceki) {               // 10 ms boyunca aynı → kararlı
    uint32_t basilan = onceki & ~simdi;  // 1 → 0 geçişi = yeni basılma
    ...
    onceki = simdi;
}
ham_onceki = simdi;
```
