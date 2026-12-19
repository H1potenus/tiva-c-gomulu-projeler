# Timer Kesmesi ile Dijital Saat — Ödev 3

Timer0'ın periyodik kesmesiyle çalışan, LCD'de `SS:DD:ss` gösteren dijital saat. Her saniye yeşil LED kısa bir süre yanar.

## Nasıl çalışıyor?

```
40 MHz sistem saati ──► Timer0A (periyodik, yük = 40 000 000 − 1) ──► her 1 s kesme
                                                                           │
                       TimerKesmesi():  sn++ → dk++ → sa++ , bayrak = 1  ◄─┘
                                                                           │
main():  bayrak == 1 ise → LCD'yi güncelle + LED'i yak / söndür  ◄─────────┘
```

- **ISR kısa tutuluyor:** Kesme sadece sayacı artırıp bayrak kaldırıyor; yavaş LCD yazma işi ana döngüde yapılıyor.
- Kesmeyle paylaşılan değişkenler `volatile` tanımlı.
- Timer yapılandırması: `TimerConfigure` → `TimerLoadSet` → `TimerIntRegister` → `TimerIntEnable` → `IntEnable` → `IntMasterEnable` → `TimerEnable`.
