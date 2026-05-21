#include <LPC17xx.h>
#include <stdio.h>

/* ---------------- LCD ---------------- */
#define RS       (1<<10)
#define EN       (1<<11)
#define LCD_DATA (0xFF<<15)

/* ---------------- BUZZER ---------------- */
#define BUZZER   (1<<27)

/* ---------------- LIMIT ---------------- */
#define MAX_VOTERS 29

/* ---------------- GLOBALS ---------------- */
unsigned int votes[3] = {0,0,0};
unsigned int total_votes = 0;
unsigned int voting_enabled = 0;

/* ---------------- DELAY ---------------- */
void delay(unsigned int ms)
{
    unsigned int i,j;
    for(i=0;i<ms;i++)
        for(j=0;j<6000;j++);
}

/* ---------------- UART0 ---------------- */
void UART0_Init(void)
{
    LPC_SC->PCONP |= (1<<3);
    LPC_SC->PCLKSEL0 |= (1<<6);

    LPC_PINCON->PINSEL0 |= (1<<4);  // TXD0 P0.2
    LPC_PINCON->PINSEL0 |= (1<<6);  // RXD0 P0.3

    LPC_UART0->LCR = 0x83;
    LPC_UART0->DLL = 162;   // 9600 baud
    LPC_UART0->DLM = 0;
    LPC_UART0->LCR = 0x03;
}

void UART0_TxChar(char ch)
{
    while(!(LPC_UART0->LSR & (1<<5)));
    LPC_UART0->THR = ch;
}

void UART0_TxString(char *str)
{
    while(*str)
        UART0_TxChar(*str++);
}

/* ---------------- I2C0 ---------------- */
void I2C0_Init(void)
{
    LPC_SC->PCONP |= (1<<7);

    LPC_PINCON->PINSEL1 |= (1<<22);  // P0.27 SDA0
    LPC_PINCON->PINSEL1 |= (1<<24);  // P0.28 SCL0

    LPC_I2C0->I2SCLH = 60;
    LPC_I2C0->I2SCLL = 60;

    LPC_I2C0->I2CONSET = (1<<6);
}

/* ---------------- LCD ---------------- */
void LCD_Command(unsigned char cmd)
{
    LPC_GPIO0->FIOCLR = LCD_DATA;
    LPC_GPIO0->FIOSET = (cmd<<15);
    LPC_GPIO0->FIOCLR = RS;
    LPC_GPIO0->FIOSET = EN;
    delay(2);
    LPC_GPIO0->FIOCLR = EN;
}

void LCD_Char(unsigned char data)
{
    LPC_GPIO0->FIOCLR = LCD_DATA;
    LPC_GPIO0->FIOSET = (data<<15);
    LPC_GPIO0->FIOSET = RS;
    LPC_GPIO0->FIOSET = EN;
    delay(2);
    LPC_GPIO0->FIOCLR = EN;
}

void LCD_String(char *str)
{
    while(*str)
        LCD_Char(*str++);
}

void LCD_Init()
{
    LPC_GPIO0->FIODIR |= RS|EN|LCD_DATA;
    delay(20);
    LCD_Command(0x38);
    LCD_Command(0x0C);
    LCD_Command(0x06);
    LCD_Command(0x01);
}

/* ---------------- RTC ---------------- */
void RTC_Init(void)
{
    LPC_SC->PCONP |= (1<<9);

    LPC_RTC->CCR = (1<<1);
    LPC_RTC->CCR = 0;

    LPC_RTC->YEAR  = 2026;
    LPC_RTC->MONTH = 2;
    LPC_RTC->DOM   = 12;

    LPC_RTC->HOUR  = 14;
    LPC_RTC->MIN   = 4;
    LPC_RTC->SEC   = 0;

    LPC_RTC->CCR = (1<<0);
}

void RTC_GetTime(char *buffer)
{
    sprintf(buffer,"%02d:%02d:%02d",
            LPC_RTC->HOUR,
            LPC_RTC->MIN,
            LPC_RTC->SEC);
}

/* ---------------- KEYPAD ---------------- */
char keypad_read()
{
    unsigned int row,col;

    char key[4][4]={
        {'1','2','3','A'},
        {'4','5','6','B'},
        {'7','8','9','C'},
        {'*','0','#','D'}
    };

    LPC_GPIO2->FIODIR |= 0x0F;
    LPC_GPIO2->FIODIR &= ~(0xF0);

    for(row=0;row<4;row++)
    {
        LPC_GPIO2->FIOSET = 0x0F;
        LPC_GPIO2->FIOCLR = (1<<row);

        for(col=4;col<8;col++)
        {
            if(!(LPC_GPIO2->FIOPIN & (1<<col)))
            {
                delay(150);
                while(!(LPC_GPIO2->FIOPIN & (1<<col)));
                return key[row][col-4];
            }
        }
    }
    return 0;
}

/* ---------------- BUZZER ---------------- */
void beep()
{
    LPC_GPIO1->FIOSET = BUZZER;
    delay(100);
    LPC_GPIO1->FIOCLR = BUZZER;
}

/* ---------------- MENU ---------------- */
void show_menu()
{
    LCD_Command(0x01);
    LCD_String("ECE CSE EEE");
    LCD_Command(0xC0);
    LCD_String("VOTE NOW !!!");
}

/* ---------------- START ---------------- */
void start_voting()
{
    char time[20];

    voting_enabled = 1;

    LCD_Command(0x01);
    LCD_String("Voting Started");

    RTC_GetTime(time);
    LCD_Command(0xC0);
    LCD_String(time);

    UART0_TxString("Voting Started\r\n");

    delay(2000);
    show_menu();
}

/* ---------------- STOP ---------------- */
void stop_voting()
{
    char time[20];

    voting_enabled = 0;

    LCD_Command(0x01);
    LCD_String("Voting Closed");

    RTC_GetTime(time);
    LCD_Command(0xC0);
    LCD_String(time);

    UART0_TxString("Voting Closed\r\n");
}

/* ---------------- CAST VOTE ---------------- */
void cast_vote(int party)
{
    if(!voting_enabled) return;

    if(total_votes>=MAX_VOTERS)
    {
        LCD_Command(0x01);
        LCD_String("Voting Closed");
        return;
    }

    votes[party]++;
    total_votes++;

    LCD_Command(0x01);
    LCD_String("Vote Recorded");
    beep();

    UART0_TxString("Vote Casted\r\n");

    delay(800);

    LCD_Command(0x01);
    LCD_String("Next Voter...");
    delay(800);

    show_menu();
}

/* ---------------- RESULTS ---------------- */
void show_results()
{
    char buf[20];

    LCD_Command(0x01);
    sprintf(buf,"ECE:%d CSE:%d",votes[0],votes[1]);
    LCD_String(buf);

    LCD_Command(0xC0);
    sprintf(buf,"EEE:%d",votes[2]);
    LCD_String(buf);

    UART0_TxString("Displaying Results\r\n");

    delay(3000);
    show_menu();
}

/* ---------------- POLL % ---------------- */
void show_polling_percent()
{
    char buf[20];

    LCD_Command(0x01);
    sprintf(buf,"Polled:%d/%d",total_votes,MAX_VOTERS);
    LCD_String(buf);

    LCD_Command(0xC0);
    sprintf(buf,"%d%%",(total_votes*100)/MAX_VOTERS);
    LCD_String(buf);

    UART0_TxString("Displaying Poll %\r\n");

    delay(2000);
    show_menu();
}

/* ---------------- RESULT % ---------------- */
void show_result_percent()
{
    char buf[20];

    if(total_votes==0)
    {
        LCD_Command(0x01);
        LCD_String("No Votes Yet");
        delay(2000);
        show_menu();
        return;
    }

    LCD_Command(0x01);
    sprintf(buf,"ECE:%d%%",(votes[0]*100)/total_votes);
    LCD_String(buf);

    LCD_Command(0xC0);
    sprintf(buf,"CSE:%d%%",(votes[1]*100)/total_votes);
    LCD_String(buf);

    delay(2000);

    LCD_Command(0x01);
    sprintf(buf,"EEE:%d%%",(votes[2]*100)/total_votes);
    LCD_String(buf);

    UART0_TxString("Displaying Result %\r\n");

    delay(2000);
    show_menu();
}

/* ---------------- RESET ---------------- */
void reset_system()
{
    votes[0]=votes[1]=votes[2]=0;
    total_votes=0;
    voting_enabled=0;

    LCD_Command(0x01);
    LCD_String("System Reset");

    UART0_TxString("System Reset\r\n");

    delay(2000);
    LCD_Command(0x01);
}

/* ---------------- MAIN ---------------- */
int main()
{
    LPC_GPIO1->FIODIR |= BUZZER;
    LPC_GPIO1->FIOCLR = BUZZER;

    LCD_Init();
    RTC_Init();
    UART0_Init();
    I2C0_Init();

    UART0_TxString("\r\nEVM SYSTEM READY\r\n");

    LCD_String("Press B to Start");

    while(1)
    {
        char k = keypad_read();
        if(k==0) continue;

        switch(k)
        {
            case 'B': start_voting(); break;
            case 'C': stop_voting(); break;

            case '1': case '2': case '3': case 'A':
                cast_vote(0); break;

            case '4': case '5': case '6':
                cast_vote(1); break;

            case '7': case '8': case '9':
                cast_vote(2); break;

            case '*': show_results(); break;
            case '0': show_polling_percent(); break;
            case '#': show_result_percent(); break;
            case 'D': reset_system(); break;

            default: break;
        }
    }
}
