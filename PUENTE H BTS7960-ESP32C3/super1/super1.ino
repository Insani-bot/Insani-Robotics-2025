// ==========================================================
// ESP32-C3 + BTS7908
// Control de motor por puerto Serial
//
// Comandos:
// A 200   -> Adelante, PWM 200 255
// R 200   -> Atrás, PWM 200
// S       -> Parada suave
// V 150   -> Cambiar velocidad objetivo
//
// PWM:
// GPIO 7 -> Canal ADELANTE
// GPIO 8 -> Canal ATRAS
// Frecuencia: 20 kHz
// Resolución: 8 bits
// ==========================================================

const int motor_R = 7;
const int motor_L = 8;

const int freq = 20000;
const int Channel0 = 0;
const int Channel1 = 1;
const int resolution = 8;

// ==========================================================
// CONFIGURACIÓN DE RAMPA
// ==========================================================

const int PASO_PWM = 5;

// Cada cuánto tiempo se modifica el PWM
const unsigned long TIEMPO_RAMPA = 10;

// Tiempo de seguridad antes de invertir
const unsigned long TIEMPO_CAMBIO = 100;


// ==========================================================
// ESTADOS DEL MOTOR
// ==========================================================

enum Direccion {
  STOP,
  ADELANTE,
  ATRAS
};

Direccion direccionActual = STOP;
Direccion direccionSolicitada = STOP;


// ==========================================================
// VARIABLES PWM
// ==========================================================

int pwmActual = 0;
int pwmObjetivo = 0;


// ==========================================================
// CONTROL DE TIEMPO
// ==========================================================

unsigned long ultimoPasoPWM = 0;

bool esperandoCambio = false;
unsigned long tiempoCambio = 0;


// ==========================================================
// SETUP
// ==========================================================

void setup() {

  Serial.begin(115200);

  // ------------------------------------------
  // Configurar PWM
  // ------------------------------------------

  ledcSetup(Channel0, freq, resolution);
  ledcSetup(Channel1, freq, resolution);

  ledcAttachPin(motor_R, Channel0);
  ledcAttachPin(motor_L, Channel1);

  // ------------------------------------------
  // Motor detenido
  // ------------------------------------------

  ledcWrite(Channel0, 0);
  ledcWrite(Channel1, 0);

  Serial.println();
  Serial.println("======================================");
  Serial.println(" ESP32-C3 + BTS7908");
  Serial.println(" Control por Serial");
  Serial.println("======================================");

  Serial.println();
  Serial.println("Comandos:");
  Serial.println("A 200  -> Adelante");
  Serial.println("R 200  -> Atras");
  Serial.println("S      -> Stop");
  Serial.println("V 150  -> Cambiar velocidad");
  Serial.println();
}


// ==========================================================
// LOOP PRINCIPAL
// ==========================================================

void loop() {

  // ------------------------------------------
  // Revisar comandos Serial
  // ------------------------------------------

  recibirSerial();

  // ------------------------------------------
  // Controlar la rampa del motor
  // ------------------------------------------

  actualizarMotor();
}


// ==========================================================
// RECIBIR COMANDOS SERIAL
// ==========================================================

void recibirSerial() {

  if (Serial.available() == 0)
    return;


  char comando = Serial.read();

  comando = toupper(comando);


  // --------------------------------------------------------
  // ADELANTE
  // --------------------------------------------------------

  if (comando == 'A') {

    int velocidad = Serial.parseInt();

    velocidad = constrain(velocidad, 0, 255);

    direccionSolicitada = ADELANTE;
    pwmObjetivo = velocidad;

    Serial.print("Solicitado ADELANTE PWM = ");
    Serial.println(velocidad);
  }


  // --------------------------------------------------------
  // ATRAS
  // --------------------------------------------------------

  else if (comando == 'R') {

    int velocidad = Serial.parseInt();

    velocidad = constrain(velocidad, 0, 255);

    direccionSolicitada = ATRAS;
    pwmObjetivo = velocidad;

    Serial.print("Solicitado ATRAS PWM = ");
    Serial.println(velocidad);
  }


  // --------------------------------------------------------
  // STOP
  // --------------------------------------------------------

  else if (comando == 'S') {

    direccionSolicitada = STOP;
    pwmObjetivo = 0;

    Serial.println("Solicitado STOP suave");
  }


  // --------------------------------------------------------
  // CAMBIAR VELOCIDAD
  // --------------------------------------------------------

  else if (comando == 'V') {

    int velocidad = Serial.parseInt();

    velocidad = constrain(velocidad, 0, 255);

    pwmObjetivo = velocidad;

    Serial.print("Nueva velocidad objetivo = ");
    Serial.println(velocidad);
  }
}


// ==========================================================
// ACTUALIZAR MOTOR
// ==========================================================

void actualizarMotor() {

  unsigned long ahora = millis();


  // --------------------------------------------------------
  // Esperar antes de cambiar dirección
  // --------------------------------------------------------

  if (esperandoCambio) {

    if (ahora - tiempoCambio >= TIEMPO_CAMBIO) {

      esperandoCambio = false;

      direccionActual = direccionSolicitada;

      Serial.println("Cambio de direccion realizado");
    }

    return;
  }


  // --------------------------------------------------------
  // ¿Se solicitó cambiar de dirección?
  // --------------------------------------------------------

  if (direccionSolicitada != direccionActual) {

    // Primero detener suavemente
    if (pwmActual > 0) {

      if (ahora - ultimoPasoPWM >= TIEMPO_RAMPA) {

        ultimoPasoPWM = ahora;

        pwmActual -= PASO_PWM;

        if (pwmActual < 0)
          pwmActual = 0;

        escribirPWM();
      }

      return;
    }


    // ----------------------------------------
    // PWM llegó a cero
    // ----------------------------------------

    escribirPWM();

    tiempoCambio = ahora;

    esperandoCambio = true;

    return;
  }


  // --------------------------------------------------------
  // Rampa de aceleración / desaceleración
  // --------------------------------------------------------

  if (pwmActual != pwmObjetivo) {

    if (ahora - ultimoPasoPWM >= TIEMPO_RAMPA) {

      ultimoPasoPWM = ahora;


      if (pwmActual < pwmObjetivo) {

        pwmActual += PASO_PWM;

        if (pwmActual > pwmObjetivo)
          pwmActual = pwmObjetivo;
      }


      else {

        pwmActual -= PASO_PWM;

        if (pwmActual < pwmObjetivo)
          pwmActual = pwmObjetivo;
      }


      escribirPWM();
    }
  }
}


// ==========================================================
// ESCRIBIR PWM
// ==========================================================

void escribirPWM() {


  // --------------------------------------------------------
  // ADELANTE
  // --------------------------------------------------------

  if (direccionActual == ADELANTE) {

    // Seguridad: canal contrario apagado
    ledcWrite(Channel1, 0);

    ledcWrite(Channel0, pwmActual);
  }

  // --------------------------------------------------------
  // ATRAS
  // --------------------------------------------------------

  else if (direccionActual == ATRAS) {

    // Seguridad: canal contrario apagado
    ledcWrite(Channel0, 0);

    ledcWrite(Channel1, pwmActual);
  }

  // --------------------------------------------------------
  // STOP
  // --------------------------------------------------------

  else {

    ledcWrite(Channel0, 0);
    ledcWrite(Channel1, 0);
  }
}
