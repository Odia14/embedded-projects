/*
  Interrupt
 
  Hardware Required:
  * LaunchPad with an LED
  
  This example code is in the public domain.
*/

// most launchpads have a red LED
#define LEDB GREEN_LED
#define LEDR 29

#define ButtonR PUSH2
// the setup routine runs once when you press reset:
void setup() {                
  // initialize the digital pin as an output.
  pinMode(LEDB, OUTPUT);     
  pinMode(LEDR, OUTPUT);     
  pinMode(ButtonR, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ButtonR), ISR_ButtonR, RISING); 
  // initialize serial communication at 9600 bits per second:
  Serial.begin(9600);
}

// the loop routine runs over and over again forever:
void loop() {
  digitalWrite(LEDR, HIGH);   // turn the LED on (HIGH is the voltage level)
  delay(2000);                // wait for a second
  digitalWrite(LEDR, LOW);    // turn the LED on (HIGH is the voltage level)
  delay(2000);                // wait for a second
}

void ISR_ButtonR () {
  digitalWrite(LEDB, HIGH);     // turn the LED on (HIGH is the voltage level)
  delayMicroseconds(1000000);   // wait for a second
  digitalWrite(LEDB, LOW);      // turn the LED on (HIGH is the voltage level)
}
