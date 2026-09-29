#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

// ==========================================================
// WIFI
// ==========================================================
const char *AP_SSID = "BTS7960-Virtual-Driver";
const char *AP_PASS = "12345678";
// ==========================================================
// PINES BTS7908
// ==========================================================
// GPIO 7 -> PWM sentido ADELANTE
// GPIO 8 -> PWM sentido ATRÁS
//
// ==========================================================
#define MOTOR_R 7
#define MOTOR_L 8
// ==========================================================

// PWM
// ==========================================================
const int pwmChannelR = 0;
const int pwmChannelL = 1;
const int pwmFreq = 20000;
const int pwmResolution = 8;
const int PWM_MAX = 255;

// ==========================================================
// VELOCIDAD
// ==========================================================

// Velocidad seleccionada por el usuario
int velocidadSeleccionada = 180;
int pwmActual = 0;
int pwmObjetivo = 0;
// ==========================================================
// DIRECCION
// ==========================================================

enum Direccion {
  STOP,
  ADELANTE,
  ATRAS
};

Direccion direccionActual = STOP;
Direccion direccionSolicitada = STOP;

// ==========================================================
// RAMPA
// ==========================================================
// Cuánto cambia el PWM por paso
const int PASO_PWM = 3;
const unsigned long TIEMPO_RAMPA = 10;
const unsigned long TIEMPO_CAMBIO = 100;

// ==========================================================
// CONTROL DE TIEMPO
// ==========================================================

unsigned long ultimoPasoPWM = 0;
bool esperandoCambio = false;
unsigned long tiempoInicioCambio = 0;

// ==========================================================
// SERVIDOR
// ==========================================================

AsyncWebServer server(80);

// ==========================================================
// HTML
// ==========================================================

const char index_html[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">

<meta name="viewport"
      content="width=device-width,
               initial-scale=1,
               user-scalable=no">

<title> 7960 WIFI MOTOR CONTROL</title>

<style>

/* =====================================================
   GENERAL
   ===================================================== */

* {
  box-sizing: border-box;
  -webkit-tap-highlight-color: transparent;
}

body {
  margin: 0;
  padding: 15px;
  min-height: 100vh;
  background: #0f0f14;
  font-family: Arial, sans-serif;
  color: white;
  text-align: center;
}

/* =====================================================
   TITULO
   ===================================================== */

h2 {
  color: #00ffc8;
  margin-top: 15px;
  margin-bottom: 20px;
}


/* =====================================================
   CARD
   ===================================================== */

.card {
  background: #1c1c25;
  margin: 15px auto;
  padding: 20px;
  border-radius: 20px;
  max-width: 430px;
  box-shadow: 0 0 20px rgba(0,255,200,0.15);
}


/* =====================================================
   ESTADO
   ===================================================== */

.estado {
  background: #101016;
  padding: 15px;
  border-radius: 15px;
  margin-bottom: 20px;
  font-weight: bold;
  font-size: 20px;
  color: #00ffc8;
}

/* =====================================================
   BOTONES
   ===================================================== */

.controls {
  display: flex;
  justify-content: center;
  gap: 12px;
}

button {
  border: none;
  border-radius: 15px;
  height: 65px;
  flex: 1;
  margin: 5px;
  font-size: 16px;
  font-weight: bold;
  color: #000;
  background: #00ffc8;
  cursor: pointer;
}

button:active {
  transform: scale(0.95);
  background: #00aa88;
}


.stop {
  width: 100%;
  height: 60px;
  margin-top: 15px;
  background: #ff4d4d;
  color: white;
}

/* =====================================================
   SLIDER
   ===================================================== */

.slider-label {
  margin-top: 15px;
  margin-bottom: 8px;
  font-size: 15px;
}

.value {
  color: #00ffc8;
  font-weight: bold;
  font-size: 18px;
}

input[type=range] {
  width: 95%;
}


/* =====================================================
   INFORMACION
   ===================================================== */

.info {

  margin-top: 20px;

  text-align: left;

  font-size: 14px;

  color: #cccccc;

}

.info-row {

  display: flex;

  justify-content: space-between;

  padding: 7px 0;

  border-bottom: 1px solid #30303a;

}

.info-value {

  color: #00ffc8;

  font-weight: bold;

}

</style>

</head>


<body>


<h2>
  INSANI MOTOR CONTROL
</h2>


<!-- =====================================================
     ESTADO
     ===================================================== -->

<div class="card">

  <div class="estado" id="estado">
    STOP
  </div>


  <div class="controls">

    <button onclick="mover('atras')">
      ◀<br>
      ATRÁS
    </button>


    <button onclick="mover('adelante')">
      ▶<br>
      ADELANTE
    </button>

  </div>


  <button class="stop"
          onclick="detener()">

    STOP

  </button>

</div>


<!-- =====================================================
     VELOCIDAD
     ===================================================== -->

<div class="card">

  <div class="slider-label">

    Velocidad:
    <span id="speedValue"
          class="value">
      180
    </span>

  </div>


  <input

    type="range"

    min="0"

    max="255"

    value="180"

    id="speed"

    oninput="cambiarVelocidad(this.value)"

  >

</div>


<!-- =====================================================
     INFORMACION
     ===================================================== -->

<div class="card">

  <div class="info">

    <div class="info-row">

      <span>
        Dirección
      </span>

      <span
        id="direccion"
        class="info-value">

        STOP

      </span>

    </div>


    <div class="info-row">

      <span>
        PWM actual
      </span>

      <span
        id="pwmActual"
        class="info-value">

        0

      </span>

    </div>


    <div class="info-row">

      <span>
        PWM objetivo
      </span>

      <span
        id="pwmObjetivo"
        class="info-value">

        0

      </span>

    </div>


    <div class="info-row">

      <span>
        Velocidad seleccionada
      </span>

      <span
        id="velSeleccionada"
        class="info-value">

        180

      </span>

    </div>

  </div>

</div>


<script>


// =====================================================
// VARIABLE VELOCIDAD
// =====================================================

let velocidad = 180;

let ultimoEnvio = 0;


// =====================================================
// CAMBIAR VELOCIDAD
// =====================================================

function cambiarVelocidad(valor) {

  velocidad = Number(valor);


  document.getElementById(
    "speedValue"
  ).innerText = velocidad;


  document.getElementById(
    "velSeleccionada"
  ).innerText = velocidad;


  const ahora = Date.now();


  /*
     Limitamos la cantidad de solicitudes
     mientras se mueve el slider.
  */

  if (
    ahora - ultimoEnvio > 80
  ) {

    ultimoEnvio = ahora;


    fetch(
      "/control?dir=velocidad&speed="
      + velocidad
    );
  }

}


// =====================================================
// MOVER ADELANTE / ATRAS
// =====================================================

function mover(direccion) {

  fetch(
    "/control?dir="
    + direccion
    + "&speed="
    + velocidad
  );

}


// =====================================================
// STOP
// =====================================================

function detener() {

  fetch(
    "/control?dir=stop"
  );

}


// =====================================================
// ESTADO
// =====================================================

function actualizarEstado() {

  fetch(
    "/status"
  )

  .then(
    response =>
      response.json()
  )

  .then(
    data => {

      document.getElementById(
        "estado"
      ).innerText =
        data.estado;


      document.getElementById(
        "direccion"
      ).innerText =
        data.estado;


      document.getElementById(
        "pwmActual"
      ).innerText =
        data.actual;


      document.getElementById(
        "pwmObjetivo"
      ).innerText =
        data.objetivo;


      document.getElementById(
        "velSeleccionada"
      ).innerText =
        data.seleccionada;

    }
  )

  .catch(
    () => {

      document.getElementById(
        "estado"
      ).innerText =
        "SIN CONEXIÓN";

    }
  );

}


// Actualizar cada 200 ms

setInterval(
  actualizarEstado,
  200
);


actualizarEstado();

</script>


</body>

</html>

)rawliteral";


// ==========================================================
// NOMBRE DE DIRECCION
// ==========================================================

String obtenerNombreDireccion() {

  if (
    direccionActual
    == ADELANTE) {
    return "ADELANTE";
  }


  if (
    direccionActual
    == ATRAS) {
    return "ATRAS";
  }


  return "STOP";
}


// ==========================================================
// ESTADO MOTOR
// ==========================================================

String obtenerEstado() {

  if (
    esperandoCambio) {

    return "CAMBIANDO";
  }


  if (
    direccionSolicitada
    != direccionActual) {

    return "CAMBIANDO";
  }


  return obtenerNombreDireccion();
}


// ==========================================================
// ESCRIBIR PWM
// ==========================================================

void escribirPWM() {

  // ========================================================
  // ADELANTE
  // ========================================================

  if (
    direccionActual
    == ADELANTE) {

    // Canal contrario OFF

    ledcWrite(
      pwmChannelL,
      0);


    // PWM adelante

    ledcWrite(
      pwmChannelR,
      pwmActual);
  }


  // ========================================================
  // ATRAS
  // ========================================================

  else if (
    direccionActual
    == ATRAS) {

    // Canal contrario OFF

    ledcWrite(
      pwmChannelR,
      0);


    // PWM atrás

    ledcWrite(
      pwmChannelL,
      pwmActual);
  }


  // ========================================================
  // STOP
  // ========================================================

  else {

    ledcWrite(
      pwmChannelR,
      0);


    ledcWrite(
      pwmChannelL,
      0);
  }
}


// ==========================================================
// SOLICITAR MOVIMIENTO
// ==========================================================

void solicitarMovimiento(
  Direccion nuevaDireccion,
  int velocidad) {

  velocidad =
    constrain(
      velocidad,
      0,
      PWM_MAX);


  velocidadSeleccionada =
    velocidad;


  direccionSolicitada =
    nuevaDireccion;


  if (
    nuevaDireccion
    == STOP) {

    pwmObjetivo = 0;

  } else {

    pwmObjetivo =
      velocidad;
  }


  Serial.print(
    "Solicitud: ");


  if (
    nuevaDireccion
    == ADELANTE) {

    Serial.print(
      "ADELANTE");

  }

  else if (
    nuevaDireccion
    == ATRAS) {

    Serial.print(
      "ATRAS");

  }

  else {

    Serial.print(
      "STOP");
  }


  Serial.print(
    " | PWM objetivo: ");

  Serial.println(
    pwmObjetivo);
}


// ==========================================================
// ACTUALIZAR MOTOR
// ==========================================================

void actualizarMotor() {

  unsigned long ahora =
    millis();


  // ========================================================
  // ESPERANDO ANTES DE CAMBIAR SENTIDO
  // ========================================================

  if (
    esperandoCambio) {

    if (
      ahora - tiempoInicioCambio
      >= TIEMPO_CAMBIO) {

      esperandoCambio =
        false;


      direccionActual =
        direccionSolicitada;


      pwmActual = 0;


      escribirPWM();


      Serial.print(
        "Direccion -> ");


      Serial.println(
        obtenerNombreDireccion());
    }


    return;
  }


  // ========================================================
  // CAMBIO DE DIRECCION
  // ========================================================

  if (
    direccionSolicitada
    != direccionActual) {

    // ------------------------------------------------------
    // Primero bajar PWM hasta 0
    // ------------------------------------------------------

    if (
      pwmActual > 0) {

      if (
        ahora - ultimoPasoPWM
        >= TIEMPO_RAMPA) {

        ultimoPasoPWM =
          ahora;


        pwmActual -=
          PASO_PWM;


        if (
          pwmActual < 0) {

          pwmActual = 0;
        }


        escribirPWM();
      }


      return;
    }


    // ------------------------------------------------------
    // PWM = 0
    // ------------------------------------------------------

    escribirPWM();


    tiempoInicioCambio =
      ahora;


    esperandoCambio =
      true;


    return;
  }


  // ========================================================
  // RAMPA DE VELOCIDAD
  // ========================================================

  if (
    pwmActual
    != pwmObjetivo) {

    if (
      ahora - ultimoPasoPWM
      >= TIEMPO_RAMPA) {

      ultimoPasoPWM =
        ahora;


      // ----------------------------------------------------
      // ACELERAR
      // ----------------------------------------------------

      if (
        pwmActual
        < pwmObjetivo) {

        pwmActual +=
          PASO_PWM;


        if (
          pwmActual
          > pwmObjetivo) {

          pwmActual =
            pwmObjetivo;
        }
      }


      // ----------------------------------------------------
      // DESACELERAR
      // ----------------------------------------------------

      else {

        pwmActual -=
          PASO_PWM;


        if (
          pwmActual
          < pwmObjetivo) {

          pwmActual =
            pwmObjetivo;
        }
      }


      escribirPWM();
    }
  }
}


// ==========================================================
// SERIAL
// ==========================================================

String serialBuffer = "";


void procesarSerial(
  String comando) {

  comando.trim();


  if (
    comando.length()
    == 0) {

    return;
  }


  char letra =
    toupper(
      comando.charAt(0));


  int valor =
    velocidadSeleccionada;


  // Si existe valor numérico

  if (
    comando.length()
    > 1) {

    valor =
      comando
        .substring(1)
        .toInt();


    valor =
      constrain(
        valor,
        0,
        PWM_MAX);
  }


  // ========================================================
  // ADELANTE
  // ========================================================

  if (
    letra == 'A') {

    solicitarMovimiento(
      ADELANTE,
      valor);
  }


  // ========================================================
  // ATRAS
  // ========================================================

  else if (
    letra == 'R') {

    solicitarMovimiento(
      ATRAS,
      valor);
  }


  // ========================================================
  // STOP
  // ========================================================

  else if (
    letra == 'S') {

    solicitarMovimiento(
      STOP,
      0);
  }


  // ========================================================
  // VELOCIDAD
  // ========================================================

  else if (
    letra == 'V') {

    velocidadSeleccionada =
      valor;


    /*
       Si el motor está en movimiento,
       modificamos el objetivo.

       Si está detenido,
       solo guardamos la velocidad.
    */

    if (
      direccionActual
      != STOP) {

      pwmObjetivo =
        velocidadSeleccionada;
    }


    Serial.print(
      "Velocidad seleccionada: ");

    Serial.println(
      velocidadSeleccionada);
  }


  else {

    Serial.println();
    Serial.println(
      "Comando no reconocido.");

    Serial.println(
      "A 180 -> Adelante");

    Serial.println(
      "R 180 -> Atras");

    Serial.println(
      "S     -> Stop");

    Serial.println(
      "V 150 -> Velocidad");

    Serial.println();
  }
}


void leerSerial() {

  while (
    Serial.available()) {

    char c =
      Serial.read();


    if (
      c == '\n') {

      procesarSerial(
        serialBuffer);


      serialBuffer =
        "";
    }


    else if (
      c != '\r') {

      serialBuffer += c;


      if (
        serialBuffer.length()
        > 50) {

        serialBuffer =
          "";
      }
    }
  }
}


// ==========================================================
// SETUP
// ==========================================================

void setup() {

  Serial.begin(
    115200);


  // ========================================================
  // PAUSA INICIAL
  // ========================================================

  delay(1500);


  Serial.println();
  Serial.println(
    "Iniciando ESP32-C3...");


  // ========================================================
  // PWM
  // ========================================================

  ledcSetup(
    pwmChannelR,
    pwmFreq,
    pwmResolution);


  ledcSetup(
    pwmChannelL,
    pwmFreq,
    pwmResolution);


  ledcAttachPin(
    MOTOR_R,
    pwmChannelR);


  ledcAttachPin(
    MOTOR_L,
    pwmChannelL);


  // Inicialmente STOP

  ledcWrite(
    pwmChannelR,
    0);


  ledcWrite(
    pwmChannelL,
    0);


  // ========================================================
  // WIFI
  // ========================================================
  //
  // ESTA PARTE CONSERVA LA MISMA CONFIGURACION
  // QUE YA COMPROBASTE QUE FUNCIONA.
  //
  // ========================================================

  WiFi.mode(
    WIFI_AP);


  WiFi.setSleep(
    false);


  WiFi.setTxPower(
    WIFI_POWER_8_5dBm);


  bool ok =
    WiFi.softAP(
      AP_SSID,
      AP_PASS,
      6);


  if (ok) {

    Serial.println(
      "AP iniciado correctamente");


    Serial.print(
      "SSID: ");

    Serial.println(
      AP_SSID);


    Serial.print(
      "IP: ");

    Serial.println(
      WiFi.softAPIP());
  }

  else {

    Serial.println(
      "ERROR iniciando AP");
  }


  // ========================================================
  // RUTA PRINCIPAL
  // ========================================================

  server.on(
    "/",
    HTTP_GET,
    [](AsyncWebServerRequest *request) {
      request->send_P(
        200,
        "text/html",
        index_html);
    });


  // ========================================================
  // CONTROL
  // ========================================================

  server.on(
    "/control",
    HTTP_GET,
    [](AsyncWebServerRequest *request) {
      if (
        !request->hasParam(
          "dir")) {

        request->send(
          400,
          "text/plain",
          "Falta dir");

        return;
      }


      String dir =
        request
          ->getParam("dir")
          ->value();


      int velocidad =
        velocidadSeleccionada;


      if (
        request->hasParam(
          "speed")) {

        velocidad =
          request
            ->getParam("speed")
            ->value()
            .toInt();


        velocidad =
          constrain(
            velocidad,
            0,
            PWM_MAX);
      }


      // ------------------------------------------------------
      // ADELANTE
      // ------------------------------------------------------

      if (
        dir == "adelante") {

        solicitarMovimiento(
          ADELANTE,
          velocidad);
      }


      // ------------------------------------------------------
      // ATRAS
      // ------------------------------------------------------

      else if (
        dir == "atras") {

        solicitarMovimiento(
          ATRAS,
          velocidad);
      }


      // ------------------------------------------------------
      // STOP
      // ------------------------------------------------------

      else if (
        dir == "stop") {

        solicitarMovimiento(
          STOP,
          0);
      }


      // ------------------------------------------------------
      // VELOCIDAD
      // ------------------------------------------------------

      else if (
        dir == "velocidad") {

        velocidadSeleccionada =
          velocidad;


        /*
           El slider no arranca el motor.

           Solo cambia el objetivo si
           actualmente está funcionando.
        */

        if (
          direccionActual
          != STOP) {

          pwmObjetivo =
            velocidadSeleccionada;
        }


        Serial.print(
          "Velocidad web: ");

        Serial.println(
          velocidadSeleccionada);
      }


      else {

        request->send(
          400,
          "text/plain",
          "Comando invalido");

        return;
      }


      request->send(
        200,
        "text/plain",
        "OK");
    });


  // ========================================================
  // ESTADO
  // ========================================================

  server.on(
    "/status",
    HTTP_GET,
    [](AsyncWebServerRequest *request) {
      String json =
        "{";


      json +=
        "\"estado\":\"";

      json +=
        obtenerEstado();

      json +=
        "\",";


      json +=
        "\"actual\":";

      json +=
        pwmActual;

      json +=
        ",";


      json +=
        "\"objetivo\":";

      json +=
        pwmObjetivo;

      json +=
        ",";


      json +=
        "\"seleccionada\":";

      json +=
        velocidadSeleccionada;


      json +=
        "}";


      request->send(
        200,
        "application/json",
        json);
    });


  // ========================================================
  // INICIAR SERVIDOR
  // ========================================================

  server.begin();


  Serial.println(
    "Servidor iniciado");


  Serial.println(
    "Abre:");


  Serial.println(
    "http://192.168.4.1");


  Serial.println();
}


// ==========================================================
// LOOP
// ==========================================================

void loop() {

  leerSerial();

  actualizarMotor();
}