#define F_CPU 8000000UL

#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>
#include <stdio.h>

// --- LCD Connections ---
#define LCD_Data_Dir DDRB
#define LCD_Command_Dir DDRC
#define LCD_Data_Port PORTB
#define LCD_Command_Port PORTC
#define RS PC2
#define RW PC3
#define EN PC4

// --- Resistor GPIOs ---
#define R1 PD0
#define R2 PD1
#define R3 PD2
#define R4 PD3

// --- Variables ---
volatile uint16_t timer_count = 0;
volatile uint16_t time = 0;

uint32_t resistors[] = {10, 1000, 100000, 1000000};

// --- LCD Functions ---
void LCD_Command(unsigned char cmnd) {
	LCD_Data_Port = cmnd;
	LCD_Command_Port &= ~(1<<RS);
	LCD_Command_Port &= ~(1<<RW);
	LCD_Command_Port |= (1<<EN);
	_delay_us(1);
	LCD_Command_Port &= ~(1<<EN);
	_delay_ms(2);
}

void LCD_Char(unsigned char char_data) {
	LCD_Data_Port = char_data;
	LCD_Command_Port |= (1<<RS);
	LCD_Command_Port &= ~(1<<RW);
	LCD_Command_Port |= (1<<EN);
	_delay_us(1);
	LCD_Command_Port &= ~(1<<EN);
	_delay_ms(1);
}

void LCD_Init(void) {
	LCD_Command_Dir = 0xFF;
	LCD_Data_Dir = 0xFF;
	_delay_ms(20);

	LCD_Command(0x38);
	LCD_Command(0x0C);
	LCD_Command(0x06);
	LCD_Command(0x01);
	LCD_Command(0x80);
}

void LCD_String(char *str) {
	while(*str) {
		LCD_Char(*str++);
	}
}

void LCD_String_xy(char row, char pos, char *str) {
	if (row == 0 && pos < 16)
		LCD_Command((pos & 0x0F)|0x80);
	else if (row == 1 && pos < 16)
		LCD_Command((pos & 0x0F)|0xC0);

	LCD_String(str);
}

void LCD_Clear() {
	LCD_Command(0x01);
	LCD_Command(0x80);
}

// --- Capacitor Measurement Logic ---
void setTimer0(void) {
	TCCR0A |= (1 << WGM01);
	TCCR0B |= (1 << CS01) | (1 << CS00); // Prescaler 64
	OCR0A = 124; // 1ms at 8MHz
	TIMSK0 |= (1 << OCIE0A);
}

void setAnalogComparator(void) {
	DIDR1 |= (1 << AIN1D) | (1 << AIN0D);  // Disable digital input
	ACSR |= (1 << ACIS1); // Interrupt on rising edge (AIN0 > AIN1)
}

float cal_capacitor(uint16_t chargeTime, uint32_t resistor_val) {
	float t = chargeTime * 0.001; // Convert ms to seconds
	float c = (t / resistor_val * 1.0986) * 1000000; // µF
	return c;
}

void setResistor(uint8_t index) {
	uint8_t pins[] = {R1, R2, R3, R4};

	// Clear all pins
	DDRD &= ~((1 << R1)|(1 << R2)|(1 << R3)|(1 << R4));
	PORTD &= ~((1 << R1)|(1 << R2)|(1 << R3)|(1 << R4));

	// Set selected pin as output high
	DDRD |= (1 << pins[index]);
	PORTD |= (1 << pins[index]);
}

void dischargeCap(void) {
	// All resistor paths to input low
	DDRD &= ~((1 << R1)|(1 << R2)|(1 << R3)|(1 << R4));
	PORTD &= ~((1 << R1)|(1 << R2)|(1 << R3)|(1 << R4));

	// Discharge through R2 (1kΩ)
	DDRD |= (1 << R2);
	PORTD &= ~(1 << R2);
	_delay_ms(500);
}

void displayLCD(float val) {
	char buffer[16];

	LCD_Clear();

	if (val <= 0.0 || val > 10000) {
		LCD_String_xy(0, 0, "Capacitance:");
		LCD_String_xy(1, 0, "Error / OutRange");
		return;
	}

	if (val < 1.0)
		snprintf(buffer, sizeof(buffer), "%.2f nF", val * 1000.0);
	else
		snprintf(buffer, sizeof(buffer), "%.2f uF", val);

	LCD_String_xy(0, 0, "Capacitance:");
	LCD_String_xy(1, 0, buffer);
}

// --- Main Program ---
int main(void) {
	LCD_Init();
	setTimer0();
	setAnalogComparator();

	// Optional: Debug LED on PC0
	DDRC |= (1 << PC0);
	PORTC &= ~(1 << PC0);

	sei();

	LCD_Clear();
	LCD_String_xy(0, 0, "Cap Meter Ready");
	_delay_ms(1000);

	void (*setResistorFn[])(void) = {setResistor, setResistor, setResistor, setResistor};

	while (1) {
		uint8_t success = 0;

		for (uint8_t i = 0; i < 4; i++) {
			dischargeCap();
			timer_count = 0;
			time = 0;

			setResistor(i);

			// Enable comparator & interrupt
			ACSR &= ~(1 << ACD);
			ACSR |= (1 << ACIE);

			// Wait for comparator ISR to set time
			uint16_t timeout = 0;
			while (time == 0 && timeout < 1000) {
				_delay_ms(1);
				timeout++;
			}

			if (time > 0 && time <= 500) {
				PORTC |= (1 << PC0); // Debug LED
				float capacitance = cal_capacitor(time, resistors[i]);
				displayLCD(capacitance);
				success = 1;
				break;
			}
		}

		if (!success) {
			LCD_Clear();
			LCD_String_xy(0, 0, "Capacitance:");
			LCD_String_xy(1, 0, "Error / No Read");
		}

		_delay_ms(2000);
		PORTC &= ~(1 << PC0); // Reset debug LED
	}

	return 0;
}

// --- Interrupt Service Routines ---
ISR(TIMER0_COMPA_vect) {
	timer_count++;
}

ISR(ANALOG_COMP_vect) {
	time = timer_count;
	timer_count = 0;
	ACSR &= ~(1 << ACIE); // Disable comparator interrupt
	ACSR |= (1 << ACD);   // Disable comparator
}
