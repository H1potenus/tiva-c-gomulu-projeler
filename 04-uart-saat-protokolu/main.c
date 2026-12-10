/*
 * Tiva C (TM4C123G) - PC'den saat al, LCD'de goster, saati kendisi ilerletsin
 * Protokol (PC -> kart):  "#SS:DD:ss\n" saati ayarla | "$yazi\n" LCD 2. satira yaz
 *                         "?" kartin saatini sor  | "!" PC baglantiyi kesti
 * Protokol (kart -> PC):  "HAZIR" acilista | "OK" ayarlandi | "ERR" hatali veri
 *                         "T=SS:DD:ss" saat cevabi | "YOK" saat henuz ayarlanmadi
 */
#include "stdbool.h"
#include "stdint.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "inc/hw_memmap.h"
#include "inc/hw_ints.h"
#include "inc/hw_uart.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/gpio.c"
#include "driverlib/uart.h"
#include "driverlib/uart.c"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"

#define RS    GPIO_PIN_0                                    // LCD RS -> PB0 (0=komut, 1=karakter)
#define EN    GPIO_PIN_1                                    // LCD E  -> PB1 (dusen kenarda LCD okur)
#define VERI  (GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7) // LCD D4-D7 -> PB4-PB7
#define LED   GPIO_PIN_1                                    // kirmizi LED -> PF1 (saniye gostergesi)

volatile int saniyeDoldu = 0;  // timer kesmesi 1 yapar, main 0 yapar (volatile: derleyici her seferinde RAM'den okusun)
int saat = 0;                  // kartin kendi saati
int dakika = 0;
int saniye = 0;
int saatAyarli = 0;            // PC'den gecerli saat geldi mi? (0=hayir, 1=evet)
int ledDurum = 0;              // LED su an yanik mi
char tampon[16];               // '#' veya '$' sonrasi gelen karakterler (LCD satiri 16 karakter)
int indeks = 0;                // tampona yazilacak siradaki yer
int tur = 0;                   // 0 = paket yok, 1 = saat paketi (#), 2 = mesaj paketi ($)
int birMs;                     // 1 ms bekleme icin SysCtlDelay degeri

void bekleMs(int ms)
{
    SysCtlDelay(birMs * ms);                        // ms kadar bos dongu
}

/* ---------------- LCD (4 bit) ---------------- */
void lcdNibble(int deger)                           // deger'in UST 4 bitini LCD'ye ver
{
    GPIOPinWrite(GPIO_PORTB_BASE, VERI, deger);     // ust 4 bit PB4-PB7'ye denk geliyor, kaydirma gerekmez
    GPIOPinWrite(GPIO_PORTB_BASE, EN, EN);          // E = 1
    SysCtlDelay(birMs / 20);                        // ~50 us
    GPIOPinWrite(GPIO_PORTB_BASE, EN, 0);           // E = 0 -> LCD veriyi bu anda okur
    SysCtlDelay(birMs / 20);                        // LCD islesin (busy flag okumadigimiz icin bekliyoruz)
}

void lcdGonder(int deger, int rsDurum)              // 8 bitlik degeri 2 parcada gonder
{
    if(rsDurum == 1){
        GPIOPinWrite(GPIO_PORTB_BASE, RS, RS);      // RS=1 -> karakter
    }
    else{
        GPIOPinWrite(GPIO_PORTB_BASE, RS, 0);       // RS=0 -> komut
    }
    lcdNibble(deger & 0xF0);                        // once ust 4 bit
    lcdNibble((deger << 4) & 0xF0);                 // sonra alt 4 bit (4 sola kaydirip uste tasidik)
}

void lcdKomut(int komut)
{
    lcdGonder(komut, 0);                            // komut gonder
    if(komut == 0x01 || komut == 0x02){
        bekleMs(2);                                 // temizle / basa don yavas komutlar, 2 ms ister
    }
}

void lcdKarakter(char c)
{
    lcdGonder(c, 1);                                // tek karakter yaz
}

void lcdYazi(char *yazi)
{
    int i = 0;
    while(yazi[i] != 0){                            // yazi sonu (0) gelene kadar
        lcdKarakter(yazi[i]);                       // karakteri yaz
        i++;                                        // sonrakine gec
    }
}

void lcdGit(int satir, int sutun)
{
    if(satir == 0){
        lcdKomut(0x80 + sutun);                     // 1. satir adresi 0x00'dan baslar
    }
    else{
        lcdKomut(0xC0 + sutun);                     // 2. satir adresi 0x40'tan baslar
    }
}

void lcdIkiHane(int sayi)                           // 7 -> "07" gibi iki haneli yaz
{
    lcdKarakter('0' + sayi / 10);                   // onlar basamagi (sayi + '0' = ASCII)
    lcdKarakter('0' + sayi % 10);                   // birler basamagi
}

void lcdBaslat(void)
{
    bekleMs(50);                                    // LCD acilisini bekle
    GPIOPinWrite(GPIO_PORTB_BASE, RS | EN, 0);      // RS=0, E=0
    lcdNibble(0x30); bekleMs(5);                    // datasheet'teki baslatma sirasi (3 kez 0x3)
    lcdNibble(0x30); bekleMs(1);
    lcdNibble(0x30); bekleMs(1);
    lcdNibble(0x20); bekleMs(1);                    // 4 bit moda gec
    lcdKomut(0x28);                                 // 4 bit, 2 satir, 5x8 font
    lcdKomut(0x0C);                                 // ekran acik, imlec kapali
    lcdKomut(0x06);                                 // yazdikca saga ilerle
    lcdKomut(0x01);                                 // ekrani temizle
}

/* ---------------- Ekran / UART yardimcilari ---------------- */
void ekranSaat(void)                                // 1. satira SS:DD:ss yaz
{
    lcdGit(0, 6);                                   // "Saat: " yazisinin hemen sonrasi
    lcdIkiHane(saat);
    lcdKarakter(':');
    lcdIkiHane(dakika);
    lcdKarakter(':');
    lcdIkiHane(saniye);
}

void ekranDurum(char *yazi)                         // 2. satira durum mesaji yaz
{
    int i = 0;
    lcdGit(1, 0);                                   // 2. satir basi
    while(yazi[i] != 0){
        lcdKarakter(yazi[i]);
        i++;
    }
    while(i < 16){                                  // satirin kalanini bosluk ile sil
        lcdKarakter(' ');                           // (eski uzun mesajdan harf kalmasin)
        i++;
    }
}

void uartYazi(char *yazi)
{
    int i = 0;
    while(yazi[i] != 0){
        UARTCharPut(UART0_BASE, yazi[i]);           // karakter karakter PC'ye gonder
        i++;
    }
}

void uartIkiHane(int sayi)
{
    UARTCharPut(UART0_BASE, '0' + sayi / 10);       // onlar
    UARTCharPut(UART0_BASE, '0' + sayi % 10);       // birler
}

void saatiGonder(void)                              // PC '?' sorunca cevap
{
    if(saatAyarli == 0){
        uartYazi("YOK\r\n");                        // henuz saat ayarlanmadi
        return;
    }
    uartYazi("T=");
    uartIkiHane(saat);
    UARTCharPut(UART0_BASE, ':');
    uartIkiHane(dakika);
    UARTCharPut(UART0_BASE, ':');
    uartIkiHane(saniye);
    uartYazi("\r\n");                               // satir sonu -> PC mesajin bittigini anlar
}

void hataVer(void)
{
    uartYazi("ERR\r\n");                            // PC'ye hata bildir
    ekranDurum("Hatali veri!");                     // LCD'de de goster
}

void komutIsle(void)                                // tampondaki "SS:DD:ss"yi kontrol et ve uygula
{
    int i, s, d, sn;

    if(indeks != 8){                                // tam 8 karakter gelmeli
        hataVer();
        return;
    }
    for(i = 0; i < 8; i++){
        if(i == 2 || i == 5){
            if(tampon[i] != ':'){                   // 3. ve 6. karakter ':' olmali
                hataVer();
                return;
            }
        }
        else{
            if(tampon[i] < '0' || tampon[i] > '9'){ // digerleri rakam olmali
                hataVer();
                return;
            }
        }
    }
    s  = (tampon[0] - '0') * 10 + (tampon[1] - '0'); // '1','4' -> 14 (ASCII'den sayiya)
    d  = (tampon[3] - '0') * 10 + (tampon[4] - '0');
    sn = (tampon[6] - '0') * 10 + (tampon[7] - '0');
    if(s > 23 || d > 59 || sn > 59){                // 25:70:99 gibi anlamsiz saatleri reddet
        hataVer();
        return;
    }
    saat = s;                                       // her sey dogru -> kartin saatini degistir
    dakika = d;
    saniye = sn;
    saatAyarli = 1;
    ekranSaat();                                    // hemen ekrana bas
    ekranDurum("Saat ayarlandi");
    uartYazi("OK\r\n");                             // PC'ye onay (eski kodundaki "ack"in yerine)
}

void mesajIsle(void)                                // '$' ile gelen yaziyi LCD 2. satira bas
{
    int i;
    lcdGit(1, 0);                                   // 2. satir basi
    for(i = 0; i < 16; i++){
        if(i < indeks){
            lcdKarakter(tampon[i]);                 // gelen karakter
        }
        else{
            lcdKarakter(' ');                       // kalan yerleri sil
        }
    }
    uartYazi("OK\r\n");                             // PC'ye "aldim" de
}

/* ---------------- Timer kesmesi: sadece bayrak kaldirir ---------------- */
void timerKesmesi(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT); // bayragi temizle, yoksa kesme durmadan tekrar gelir
    saniyeDoldu = 1;                                // 1 saniye doldu haberi; asil is main'de
}

int main(void)
{
    int gelenchar;

    SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_XTAL_16MHZ|SYSCTL_OSC_MAIN); // 40 MHz
    birMs = SysCtlClockGet() / 3000;                // SysCtlDelay 1 tur = 3 cevrim -> 1 ms

    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);    // PC haberlesmesi
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);    // UART pinleri PA0/PA1
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);    // LCD
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);    // LED
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);   // 1 saniye sayaci
    bekleMs(1);                                     // birimlerin saati otursun

    GPIOPinConfigure(GPIO_PA0_U0RX);                // PA0 = RX
    GPIOPinConfigure(GPIO_PA1_U0TX);                // PA1 = TX
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0|GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 9600,
                        UART_CONFIG_WLEN_8|UART_CONFIG_STOP_ONE|UART_CONFIG_PAR_NONE); // 9600 8N1
    UARTEnable(UART0_BASE);

    GPIOPinTypeGPIOOutput(GPIO_PORTB_BASE, RS | EN | VERI); // LCD pinleri cikis
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, LED);            // LED cikis

    lcdBaslat();
    lcdYazi("Saat: --:--:--");                      // saat gelene kadar cizgi
    ekranDurum("PC bekleniyor");

    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);              // surekli tekrar eden sayac
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);     // 40.000.000 cevrim = 1 sn
    TimerIntRegister(TIMER0_BASE, TIMER_A, timerKesmesi);         // kesme gelince bu fonksiyon
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);              // sayac bitince kesme uret
    IntEnable(INT_TIMER0A);                                       // NVIC'te izin ver
    IntMasterEnable();                                            // tum kesmelere izin
    TimerEnable(TIMER0_BASE, TIMER_A);                            // saymaya basla

    uartYazi("HAZIR\r\n");                          // eski "ABC"nin yerine: kart acildi haberi

    while(1){
        /* 1) PC'den karakter geldiyse isle (eski kodundaki yapi) */
        if(UARTCharsAvail(UART0_BASE)){
            gelenchar = UARTCharGet(UART0_BASE);    // 1 karakter al

            if(gelenchar == '#'){                   // saat paketi basliyor
                indeks = 0;                         // tamponu bastan doldur
                tur = 1;
            }
            else if(gelenchar == '$'){              // mesaj paketi basliyor
                indeks = 0;
                tur = 2;
            }
            else if(gelenchar == '?'){              // PC kartin saatini soruyor
                saatiGonder();
            }
            else if(gelenchar == '!'){              // PC portu kapatiyor
                ekranDurum("PC baglantisi yok");    // saat yine de saymaya devam eder
            }
            else if(gelenchar == '\n' || gelenchar == '\r'){ // paket bitti
                if(tur == 1){
                    komutIsle();                    // saat mi? kontrol et, uygula
                }
                else if(tur == 2){
                    mesajIsle();                    // mesaj mi? ekrana yaz
                }
                tur = 0;                            // yeni paketi bekle
            }
            else if(tur != 0){                      // baslangic ile '\n' arasindaki karakterler
                if(indeks < 16){
                    tampon[indeks] = gelenchar;     // tampona ekle
                    indeks++;
                }
                else{
                    hataVer();                      // 16'dan uzun -> bozuk paket
                    tur = 0;
                }
            }
        }

        /* 2) 1 saniye dolduysa saati ilerlet */
        if(saniyeDoldu == 1){
            saniyeDoldu = 0;                        // bayragi indir
            saniye++;
            if(saniye == 60){ saniye = 0; dakika++; }
            if(dakika == 60){ dakika = 0; saat++; }
            if(saat == 24){ saat = 0; }

            if(ledDurum == 0){                      // LED her saniye yan/son -> kart calisiyor
                GPIOPinWrite(GPIO_PORTF_BASE, LED, LED);
                ledDurum = 1;
            }
            else{
                GPIOPinWrite(GPIO_PORTF_BASE, LED, 0);
                ledDurum = 0;
            }

            if(saatAyarli == 1){
                ekranSaat();                        // ayarlandiysa ekrani guncelle
            }
        }
    }
}
