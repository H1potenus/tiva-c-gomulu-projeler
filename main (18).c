#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#define LCD_PORT GPIO_PORTB_BASE
#define LCD_RS GPIO_PIN_0
#define LCD_E GPIO_PIN_1
#define LCD_DATA (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

void bekle_ms(uint32_t ms) { SysCtlDelay((SysCtlClockGet() / 3000) * ms); }
void LCD_Yarim(uint8_t veri) // ust 4 biti PB4-PB7'ye yazar, E darbesi verir
{
    GPIOPinWrite(LCD_PORT, LCD_DATA, veri); //verinin ust 4 byte i yazilir
    GPIOPinWrite(LCD_PORT, LCD_E, LCD_E); //0x02 e ye istenen darbe yollanir
    bekle_ms(1);
    GPIOPinWrite(LCD_PORT, LCD_E, 0x00);
    bekle_ms(1);
}
void LCD_Komut(uint8_t komut) // RS = 0, once ust sonra alt 4 bit
{
    GPIOPinWrite(LCD_PORT, LCD_RS, 0x00); //RS 0
    LCD_Yarim(komut);
    LCD_Yarim(komut<<4); //kaydirma
    if (komut < 3) bekle_ms(2); //3 ms den kucuk komutlara bekleme eklenir, temizle 2sn mesela buna yetmez 01 02 icin yani
}
void LCD_Karakter(char c) // RS = 1, once ust sonra alt 4 bit
{
    GPIOPinWrite(LCD_PORT, LCD_RS, LCD_RS);
    LCD_Yarim(c);
    LCD_Yarim(c<<4); //kaydir
    bekle_ms(1);
}

void LCD_Temizle(void) { LCD_Komut(0x01); }

void LCD_Baslat(void) // 3 x 0x30, 0x20, 0x28, 0x0C, 0x06, 0x01
{

    GPIOPinWrite(LCD_PORT, LCD_RS | LCD_E,0  ); //RS 0, E 0, komutlara hazirlik

    bekle_ms(50); //8 bit moda aliyor once, garanti olsun diye
    LCD_Yarim(0x30);
    bekle_ms(5);
    LCD_Yarim(0x30);
    bekle_ms(5);
    LCD_Yarim(0x30);
    bekle_ms(5);

    LCD_Yarim(0x20); //burda 4bit moda geciyoruz
    bekle_ms(5);

    LCD_Komut(0x28); // 4-bit, 2 satır, 5x8 font
    bekle_ms(5);
    LCD_Komut(0x0C);// ekran açık, imleç kapalı
    bekle_ms(5);
    LCD_Komut( 0x06);// yazdıkça imleç sağa kaysın
    bekle_ms(5);
    LCD_Komut(0x01);// ekranı temizle
    bekle_ms(5);

}
void LCD_Git(uint8_t satir, uint8_t sutun)
{
    if(satir==1){LCD_Komut(0x80 +sutun);} //template olarak verilmisti, 0x80 den basliyor ilk satir
    else{LCD_Komut(0xC0 +sutun);} //ikinci satirin basladigi yer


}
void LCD_Yazi(const char *s) {
    while (*s != 0)          //pointer mantigi
        {
            LCD_Karakter(*s);
            s++;
        }
}
int main(void)
{

 SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN); // 40 MHz
 SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
 while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}
 GPIOPinTypeGPIOOutput(LCD_PORT, LCD_RS | LCD_E | LCD_DATA);

 LCD_Baslat();
 LCD_Git(1, 1); LCD_Yazi("Tiva C TM4C123");
 LCD_Git(2, 3); LCD_Yazi("HD44780 4-bit");

 bekle_ms(3000);

 LCD_Temizle();
 bekle_ms(10);

LCD_Komut(0x0F); //imlec ve yanip sonsun
LCD_Git(1, 16); LCD_Yazi("KAYAN YAZI");


 while (1) {
     LCD_Komut(0x18); // sola kaydirma
     bekle_ms(400);
 }
}
