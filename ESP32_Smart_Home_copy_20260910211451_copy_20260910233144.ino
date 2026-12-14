#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>

const char *ssid = "Nothing 1";
const char *password = "Sharma01";

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

// Create an Event Source on /events
AsyncEventSource events("/events");

struct device {
  const int id;
  const int pin;        // LED Output Pin
  const int buttonPin;  // Tactile Button Input Pin
  int prevButtonState;  // HIGH: Not Pressed, LOW: Pressed
  int status;           // 0: OFF, 1: ON
};

// 3 Devices: Red, Green, Yellow
struct device d1 = { 1, 32, 33, HIGH, 0 }; 
struct device d2 = { 2, 25, 26, HIGH, 0 }; 
struct device d3 = { 3, 27, 14, HIGH, 0 }; 

String processor(const String &var) {
  if (var == "btn1txt") {
    return d1.status == 0 ? "ON" : "OFF";
  } else if (var == "btn2txt") {
    return d2.status == 0 ? "ON" : "OFF";
  } else if (var == "btn3txt") {
    return d3.status == 0 ? "ON" : "OFF";
  } else if (var == "btn1class") {
    return d1.status == 0 ? "button" : "button2";
  } else if (var == "btn2class") {
    return d2.status == 0 ? "button" : "button2";
  } else if (var == "btn3class") {
    return d3.status == 0 ? "button" : "button2";
  }

  return String();
}

const char index_html[] PROGMEM = R"rawliteral(
  <!DOCTYPE HTML><html>
  <head>
    <meta name='viewport' content='width=device-width, initial-scale=1'>
    <title>ESP32 Home Automation</title>
    <style>
    html { font-family: arial; display: inline-block; margin: 0px auto; text-align: center;}
    .button {
      background-color: mediumseagreen;
      border: none;
      color: white;
      padding: 10px 15px;
      text-decoration: none;
      font-size: 24px;
      cursor: pointer;
      margin: 3px;
    }
    .button2 {
      background-color: gray;
      border: none;
      color: white;
      padding: 10px 15px;
      text-decoration: none;
      font-size: 24px;
      cursor: pointer;
      margin: 3px;
    }
    .button3 {
      background-color: crimson;
      border: none;
      color: white;
      padding: 5px 10px;
      text-decoration: none;
      font-size: 22px;
      cursor: pointer;
      margin: 2px;
    }
    </style>
  </head>
  <body>
      <h1>ESP32 SMART Home!</h1>
      <h3 style='color: red;'>R LED State</h3>
      <p><a href='/set?button_id=1'><button id='btn1' class='%btn1class%'>%btn1txt%</button></a></p>
      <h3 style='color: green;'>G LED State</h3>
      <p><a href='/set?button_id=2'><button id='btn2' class='%btn2class%'>%btn2txt%</button></a></p>
      <h3 style='color: orange;'>Y LED State</h3>
      <p><a href='/set?button_id=3'><button id='btn3' class='%btn3class%'>%btn3txt%</button></a></p>
      <p><a href='/reset'><button class='button3'>Reset ALL</button></a></p>
      <script>
      if (!!window.EventSource) {
        var source = new EventSource('/events');
        source.addEventListener('toggleState', function(e) {
          console.log(e.data);
          let jsonData = JSON.parse(e.data);
          const element = document.getElementById(jsonData.id);
          if(jsonData.status == 1){
            element.innerHTML = 'OFF';
            element.className = "button2";    
          }else{
            element.innerHTML = 'ON';
            element.className = "button";
          }
        }, false);
      }
</script>
</body>
</html>)rawliteral";

void togglePinState(struct device *d);
void resetAll();
void handleTactileButton(struct device *d);

void setup() {
  Serial.begin(115200);

  // Set LED output pins
  pinMode(d1.pin, OUTPUT);
  pinMode(d2.pin, OUTPUT);
  pinMode(d3.pin, OUTPUT);

  // Set Button input pins with internal Pull-up enabled
  pinMode(d1.buttonPin, INPUT_PULLUP);
  pinMode(d2.buttonPin, INPUT_PULLUP);
  pinMode(d3.buttonPin, INPUT_PULLUP);

  digitalWrite(d1.pin, LOW);
  digitalWrite(d2.pin, LOW);
  digitalWrite(d3.pin, LOW);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.println("");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  if (!MDNS.begin("esp32")) {
    Serial.println("Error setting up MDNS responder!");
    while (1) {
      delay(1000);
    }
  }
  Serial.println("mDNS responder started");
  MDNS.addService("http", "tcp", 80);

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html, processor);
  });

  server.on("/set", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("button_id")) {
      int idValue = request->getParam("button_id")->value().toInt();
      if (idValue == d1.id) togglePinState(&d1);
      else if (idValue == d2.id) togglePinState(&d2);
      else if (idValue == d3.id) togglePinState(&d3);
    }
    request->send_P(200, "text/html", index_html, processor);
  });

  server.on("/reset", HTTP_GET, [](AsyncWebServerRequest *request) {
    resetAll();
    request->send_P(200, "text/html", index_html, processor);
  });

  events.onConnect([](AsyncEventSourceClient *client) {
    if (client->lastId()) {
      Serial.printf("Client reconnected! Last message ID: %u\n", client->lastId());
    }
    client->send("hello!", NULL, millis(), 10000);
  });
  server.addHandler(&events);

  server.begin();
  Serial.println("HTTP server started");
}

void loop() {
  handleTactileButton(&d1);
  handleTactileButton(&d2);
  handleTactileButton(&d3);
  delay(10);
}

void handleTactileButton(struct device *d) {
  int currentButtonState = digitalRead(d->buttonPin);

  // Trigger toggle on falling edge (transition from HIGH/unpressed to LOW/pressed)
  if (d->prevButtonState == HIGH && currentButtonState == LOW) {
    togglePinState(d);
    delay(200); // Debounce delay
  }

  d->prevButtonState = currentButtonState;
}

void togglePinState(struct device *d) {
  if (d->status == 0) {
    digitalWrite(d->pin, HIGH);
    d->status = 1;
  } else {
    digitalWrite(d->pin, LOW);
    d->status = 0;
  }

  char data[500];
  snprintf(data, 500, "{\"id\":\"btn%d\", \"status\":%d}", d->id, d->status);
  events.send(data, "toggleState", millis());
}


void resetAll() {
  if (d1.status == 1) togglePinState(&d1);
  if (d2.status == 1) togglePinState(&d2);
  if (d3.status == 1) togglePinState(&d3);
}