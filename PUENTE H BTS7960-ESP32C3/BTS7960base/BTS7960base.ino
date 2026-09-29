//C3 super mini

const int motor_R = 7;
const int motor_L = 8;
const int freq = 20000; //20kHz
const int Channel0 = 0;
const int Channel1 = 1;
const int resolution = 8;

void setup() {
  ledcSetup(Channel0, freq, resolution);
  ledcSetup(Channel1, freq, resolution);
  ledcAttachPin(motor_R, Channel0);
  ledcAttachPin(motor_L, Channel1);
}

void loop() {
  ledcWrite(Channel1, 0);
  delay(500);

  for (int i = 0; i < 255; i++) {
    ledcWrite(Channel0, i);
    delay(10);
  }

  ledcWrite(Channel0, 0);
  delay(500);

  for (int i = 0; i < 255; i++) {
    ledcWrite(Channel1, i);
    delay(10);
  }
}