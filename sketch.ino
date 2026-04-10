#include <math.h>

#define NTC_NOMINAL     10000
#define TEMP_NOMINAL    25
#define B_COEFFICIENT   3950
#define SERIES_RESISTOR 10000
#define ADC_MAX         1023

#define TEMP_LOW        28
#define TEMP_HIGH       35

volatile uint8_t  timer_flag = 0;
volatile uint8_t  system_on  = 1;
volatile uint16_t ovf_count  = 0;

void fan_enable() {
  TCCR1A |= (1 << COM1A1);
}

void fan_disable() {
  TCCR1A &= ~(1 << COM1A1);
  PORTB  &= ~(1 << PB1);
  OCR1A   = 0;
}

void setup() {
  Serial.begin(9600);

  DDRB  |=  (1 << PB0) | (1 << PB1);
  PORTB &= ~((1 << PB0) | (1 << PB1));

  DDRD  |=  (1 << PD6) | (1 << PD7);
  DDRD  &= ~(1 << PD2);
  PORTD &= ~((1 << PD6) | (1 << PD7));
  PORTD |=  (1 << PD2);

  ADMUX  = (1 << REFS0);
  ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

  TCCR1A = (1 << COM1A1) | (1 << WGM10);
  TCCR1B = (1 << CS11);
  OCR1A  = 0;

  TIMSK1 = (1 << TOIE1);
  sei();
}

ISR(TIMER1_OVF_vect) {
  ovf_count++;
  if (ovf_count >= 1961) {
    ovf_count  = 0;
    timer_flag = 1;
  }
}

uint16_t adc_read(uint8_t ch) {
  ADMUX  = (ADMUX & 0xF0) | (ch & 0x0F);
  ADCSRA |= (1 << ADSC);
  while (ADCSRA & (1 << ADSC));
  return ADC;
}

float adc_to_temp(uint16_t adc_val) {
  if (adc_val == 0 || adc_val >= ADC_MAX) adc_val = 1;
  float r = (float)SERIES_RESISTOR * adc_val / (ADC_MAX - adc_val);
  float s = log(r / NTC_NOMINAL) / B_COEFFICIENT + 1.0 / (TEMP_NOMINAL + 273.15);
  return (1.0 / s) - 273.15;
}

void update_leds(float temp) {
  PORTB &= ~(1 << PB0);
  PORTD &= ~((1 << PD6) | (1 << PD7));

  if (temp >= TEMP_HIGH) {
    PORTB |= (1 << PB0);
  } else if (temp >= TEMP_LOW) {
    PORTD |= (1 << PD7);
  } else {
    PORTD |= (1 << PD6);
  }
}

uint16_t temp_to_pwm(float temp) {
  if (temp <= TEMP_LOW)  return 0;
  if (temp >= TEMP_HIGH) return 255;
  return (uint16_t)((temp - TEMP_LOW) / (float)(TEMP_HIGH - TEMP_LOW) * 255);
}

void loop() {

  if (!(PIND & (1 << PD2))) {
    volatile uint16_t db = 0;
    while (db < 15000) db++;

    if (!(PIND & (1 << PD2))) {
      system_on ^= 1;

      if (!system_on) {
        PORTB &= ~(1 << PB0);
        PORTD &= ~((1 << PD6) | (1 << PD7));
        fan_disable();
        Serial.println("=== Sistem MATI ===");
      } else {
        fan_enable();
        Serial.println("=== Sistem HIDUP ===");
      }

      while (!(PIND & (1 << PD2)));
    }
  }

  if (timer_flag) {
    timer_flag = 0;

    if (system_on) {
      uint16_t adc_val = adc_read(0);
      float    temp    = adc_to_temp(adc_val);

      update_leds(temp);
      OCR1A = temp_to_pwm(temp);

      Serial.print("ADC: ");        Serial.print(adc_val);
      Serial.print(" | V_A0: ");    Serial.print(adc_val * 5.0 / 1023.0, 2);
      Serial.print(" V | Temp: ");  Serial.print(temp, 1);
      Serial.print(" C | OCR1A: "); Serial.print(OCR1A);
      Serial.print("/255 | V_fan: ");
      Serial.print(OCR1A * 5.0 / 255.0, 2);
      Serial.println(" V");
    }
  }
}