#include <stdint.h>                 // uint8_t, uint32_t gibi tipler icin
#include <stdbool.h>                // bool tipi icin
#include "inc/hw_memmap.h"          // GPIO_PORTB_BASE, TIMER0_BASE gibi adresler
#include "inc/hw_ints.h"            // INT_TIMER0A kesme numarasi icin
#include "driverlib/sysctl.h"       // saat ayari ve cevre birimi acma fonksiyonlari
#include "driverlib/gpio.h"         // GPIO fonksiyonlari
#include "driverlib/timer.h"        // Timer fonksiyonlari
#include "driverlib/interrupt.h"    // Kesme (interrupt) fonksiyonlari

#define LCD_PORT GPIO_PORTB_BASE                                   // LCD B portuna bagli
#define LCD_RS   GPIO_PIN_0                                        // RS pini PB0
#define LCD_E    GPIO_PIN_1                                        // E pini PB1
#define LCD_DATA (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7) // veri pinleri PB4-PB7
#define YESIL_LED GPIO_PIN_3                                       // kart uzerindeki yesil LED PF3

volatile uint8_t sn = 0;            // saniye degiskeni (kesmede degistigi icin volatile)
volatile uint8_t dk = 0;            // dakika degiskeni
volatile uint8_t sa = 0;            // saat degiskeni
volatile uint8_t bayrak = 0;        // 1 saniye doldu mu? (1 = doldu)

/* ----------------- LCD FONKSIYONLARI (odev1) ----------------- */

void bekle_ms(uint32_t ms) { SysCtlDelay((SysCtlClockGet() / 3000) * ms); } // ms cinsinden bekleme

void LCD_Yarim(uint8_t veri)                        // ust 4 biti PB4-PB7'ye yazar, E darbesi verir
{
    GPIOPinWrite(LCD_PORT, LCD_DATA, veri);         // verinin ust 4 biti yazilir
    GPIOPinWrite(LCD_PORT, LCD_E, LCD_E);           // E = 1
    bekle_ms(1);                                    // kisa bekleme
    GPIOPinWrite(LCD_PORT, LCD_E, 0x00);            // E = 0, LCD veriyi okur
    bekle_ms(1);                                    // kisa bekleme
}

void LCD_Komut(uint8_t komut)                       // RS = 0, komut gonderir
{
    GPIOPinWrite(LCD_PORT, LCD_RS, 0x00);           // RS = 0 (komut modu)
    LCD_Yarim(komut);                               // ust 4 bit
    LCD_Yarim(komut << 4);                          // alt 4 bit (sola kaydirarak)
    if (komut < 3) bekle_ms(2);                     // 0x01 ve 0x02 komutlari uzun surer
}

void LCD_Karakter(char c)                           // RS = 1, karakter gonderir
{
    GPIOPinWrite(LCD_PORT, LCD_RS, LCD_RS);         // RS = 1 (veri modu)
    LCD_Yarim(c);                                   // ust 4 bit
    LCD_Yarim(c << 4);                              // alt 4 bit
    bekle_ms(1);                                    // kisa bekleme
}

void LCD_Baslat(void)                               // LCD'yi 4 bit modda baslatir
{
    GPIOPinWrite(LCD_PORT, LCD_RS | LCD_E, 0);      // RS = 0, E = 0
    bekle_ms(50);                                   // LCD'nin acilmasini bekle
    LCD_Yarim(0x30); bekle_ms(5);                   // 8 bit mod komutu 1
    LCD_Yarim(0x30); bekle_ms(5);                   // 8 bit mod komutu 2
    LCD_Yarim(0x30); bekle_ms(5);                   // 8 bit mod komutu 3
    LCD_Yarim(0x20); bekle_ms(5);                   // 4 bit moda gec
    LCD_Komut(0x28); bekle_ms(5);                   // 4 bit, 2 satir, 5x8 font
    LCD_Komut(0x0C); bekle_ms(5);                   // ekran acik, imlec kapali
    LCD_Komut(0x06); bekle_ms(5);                   // yazdikca imlec saga kaysin
    LCD_Komut(0x01); bekle_ms(5);                   // ekrani temizle
}

void LCD_Git(uint8_t satir, uint8_t sutun)          // imleci istenen yere goturur
{
    if (satir == 1) { LCD_Komut(0x80 + sutun); }    // 1. satir 0x80'den baslar
    else            { LCD_Komut(0xC0 + sutun); }    // 2. satir 0xC0'dan baslar
}

void LCD_IkiHane(uint8_t sayi)                      // 0-99 arasi sayiyi 2 hane yazar
{
    LCD_Karakter('0' + sayi / 10);                  // onlar basamagi (ornek 35 -> '3')
    LCD_Karakter('0' + sayi % 10);                  // birler basamagi (ornek 35 -> '5')
}

void SaatYaz(void)                                  // sol alt koseye SS:DD:SS yazar
{
    LCD_Git(2, 0);                                  // 2. satir, 0. sutun = sol alt kose
    LCD_IkiHane(sa);                                // saati yaz
    LCD_Karakter(':');                              // ayirici
    LCD_IkiHane(dk);                                // dakikayi yaz
    LCD_Karakter(':');                              // ayirici
    LCD_IkiHane(sn);                                // saniyeyi yaz
}

/* ----------------- TIMER KESMESI (odev3) ----------------- */

void TimerKesmesi(void)                             // her 1 saniyede bir calisir
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT); // kesme bayragini temizle (yoksa surekli girer)

    sn = sn + 1;                                    // saniyeyi 1 artir
    if (sn == 60) { sn = 0; dk = dk + 1; }          // 60 sn olunca sn=0, dk 1 artar
    if (dk == 60) { dk = 0; sa = sa + 1; }          // 60 dk olunca dk=0, saat 1 artar
    if (sa == 24) { sa = 0; }                       // saat 24 olunca sifirla

    bayrak = 1;                                     // ana donguye "1 sn doldu" haberi ver
}

/* ----------------- ANA PROGRAM ----------------- */

int main(void)
{
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN); // 40 MHz

    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);    // B portunu ac (LCD)
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);    // F portunu ac (LED)
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);   // Timer0'i ac
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}  // B portu hazir olana kadar bekle
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF)) {}  // F portu hazir olana kadar bekle
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0)) {} // Timer0 hazir olana kadar bekle

    GPIOPinTypeGPIOOutput(LCD_PORT, LCD_RS | LCD_E | LCD_DATA); // LCD pinleri cikis
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, YESIL_LED);          // yesil LED pini cikis

    LCD_Baslat();                                   // LCD'yi baslat
    SaatYaz();                                      // ilk olarak 00:00:00 yaz

    // --- TIMER SET-UP KISMI ---
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);              // Timer0 periyodik (surekli tekrar) mod
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);     // 40.000.000 sayim = 1 saniye
    TimerIntRegister(TIMER0_BASE, TIMER_A, TimerKesmesi);         // kesme gelince TimerKesmesi calissin
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);              // sure dolunca kesme uretsin
    IntEnable(INT_TIMER0A);                                       // NVIC'te Timer0A kesmesini ac
    IntMasterEnable();                                            // tum kesmelere genel izin ver
    TimerEnable(TIMER0_BASE, TIMER_A);                            // Timer0'i calistir

    while (1)                                       // sonsuz dongu
    {
        if (bayrak == 1)                            // 1 saniye dolduysa
        {
            bayrak = 0;                             // bayragi indir
            GPIOPinWrite(GPIO_PORTF_BASE, YESIL_LED, YESIL_LED); // yesil LED yak
            SaatYaz();                              // LCD'deki saati guncelle
            bekle_ms(100);                          // LED kisa sure yanik kalsin
            GPIOPinWrite(GPIO_PORTF_BASE, YESIL_LED, 0);         // yesil LED sondur
        }
    }
}
