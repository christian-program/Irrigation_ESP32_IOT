#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>

//configuration wifi
const char* ssid = "A16 de DEOGRACIAS"; 
const char* password = "DKM11234";

// --- SERVEUR WEB ET WEBSOCKET ---
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

//definir les pins
const int ledTemoinPin = 2; // G2 LED témoin de la pompe
const int ledVertePin = 4;  // G4 LED sol fertile
const int ledRougePin = 5;  // G5 LED sol pauvre ou salin
const int fcPin = 34; // G34 capteur FC28
const int conductivitePin =  36; // SP Potentionmetre (ou capteur conductivité)
const int relaiPompe = 16; // G16 Relai

// --- VARIABLES GLOBALES ---
float humidity = 0.0;
float conductivity = 0.0;
String conductivityStatus = "N/A";
bool pumpState = false;
bool isAutomaticMode = true;

// --- VARIABLES POUR CLIGNOTEMENT LED TEMOIN ---
unsigned long previousMillisBlink = 0;
const long intervalBlink = 500; // Intervalle pour clignoter toutes les secondes (500ms ON, 500ms OFF)
int ledBlinkState = LOW;

// --- CALIBRATION DES CAPTEURS (ajustez si besoin) ---
// Pour l'humidité : la valeur analogique est plus HAUTE quand le sol est SEC.
const int HUMIDITY_DRY = 3000; // Valeur analogique approximative pour un sol sec
const int HUMIDITY_WET = 1500; // Valeur analogique approximative pour un sol trempé
// Pour la conductivité : à calibrer. On simule une plage de 0 à 5 mS/cm.
const int CONDUCTIVITY_MIN = 0;
const int CONDUCTIVITY_MAX = 4095;

// --- PAGE WEB (HTML, CSS, JAVASCRIPT) ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="fr">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Système d'Irrigation</title>
    <style>
        :root {
            --card-bg: rgba(255, 255, 255, 0.9);
            --text-color: #2c3e50;
            --primary-color: #2980b9;
            --off-color: #c0392b;
            --on-color: #27ae60;
            --neutral-color: #7f8c8d;
        }
        body {
            font-family: 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;
            margin: 0;
            padding: 20px;
            background-image: url('https://i.postimg.cc/13REGQwz/corn-field-bg.jpg');
            background-size: cover;
            background-position: center;
            background-attachment: fixed;
            display: flex;
            justify-content: center;
            align-items: center;
            min-height: 100vh;
            color: var(--text-color);
        }
        .container {
            display: flex;
            flex-wrap: wrap;
            gap: 25px;
            justify-content: center;
        }
        .card {
            background: var(--card-bg);
            backdrop-filter: blur(8px);
            border-radius: 15px;
            padding: 25px;
            box-shadow: 0 8px 25px rgba(0, 0, 0, 0.15);
            text-align: center;
            width: 280px;
            border: 1px solid rgba(255, 255, 255, 0.2);
        }
        .card h2 {
            margin-top: 0;
            font-size: 1.3rem;
            color: #34495e;
            margin-bottom: 20px;
        }
        /* Barre de progression circulaire */
        .progress-circle {
            position: relative;
            width: 160px;
            height: 160px;
            border-radius: 50%;
            background: conic-gradient(var(--primary-color) 0deg, #ecf0f1 0deg);
            margin: 20px auto;
            display: flex;
            justify-content: center;
            align-items: center;
            transition: background 0.5s;
        }
        .progress-circle::before {
            content: '';
            position: absolute;
            width: 130px;
            height: 130px;
            background: white;
            border-radius: 50%;
            box-shadow: inset 0 0 10px rgba(0,0,0,0.05);
        }
        .progress-value {
            position: relative;
            font-size: 2.8rem;
            font-weight: 600;
        }
        /* Barre de progression rectangulaire */
        .progress-bar-container {
            width: 100%;
            background-color: #ecf0f1;
            border-radius: 10px;
            margin: 15px 0;
            overflow: hidden;
        }
        .progress-bar {
            width: 0%;
            height: 22px;
            background-color: var(--primary-color);
            border-radius: 10px;
            transition: width 0.5s ease-in-out;
            text-align: center;
            line-height: 22px;
            color: white;
            font-size: 0.8rem;
            font-weight: bold;
        }
        .info {
            font-size: 1.1rem;
            margin: 15px 0;
        }
        .info span {
            font-weight: bold;
            color: #34495e;
        }
        /* Boutons */
        button {
            padding: 12px 25px;
            border: none;
            border-radius: 8px;
            cursor: pointer;
            font-size: 1rem;
            font-weight: bold;
            transition: all 0.2s;
            margin-top: 10px;
            color: white;
        }
        button:active {
            transform: scale(0.96);
        }
        .btn-mode {
            background-color: var(--neutral-color);
        }
        .btn-mode:hover {
            background-color: #95a5a6;
        }
        /* Interrupteur ON/OFF */
        .switch {
            position: relative;
            display: inline-block;
            width: 80px;
            height: 40px;
            margin: 10px auto;
        }
        .switch input { display: none; }
        .slider {
            position: absolute;
            cursor: pointer;
            top: 0; left: 0; right: 0; bottom: 0;
            background-color: var(--off-color);
            transition: .4s;
            border-radius: 40px;
        }
        .slider:before {
            position: absolute;
            content: "";
            height: 32px; width: 32px;
            left: 4px; bottom: 4px;
            background-color: white;
            transition: .4s;
            border-radius: 50%;
        }
        input:checked + .slider { background-color: var(--on-color); }
        input:checked + .slider:before { transform: translateX(40px); }
        input:disabled + .slider { background-color: #bdc3c7; cursor: not-allowed; }
    </style>
</head>
<body>
    <div class="container">
        <!-- Carte Humidité -->
        <div class="card">
            <h2>Humidité du Sol</h2>
            <div id="humidity-circle" class="progress-circle">
                <span id="humidity-value" class="progress-value">0%</span>
            </div>
        </div>

        <!-- Carte Conductivité -->
        <div class="card">
            <h2>Conductivité</h2>
            <div class="info">Valeur: <span id="conductivity-value">0.00</span> mS/cm</div>
            <div class="progress-bar-container">
                <div id="conductivity-bar" class="progress-bar"></div>
            </div>
            <div class="info">Sol: <span id="conductivity-status">N/A</span></div>
        </div>

        <!-- Carte Contrôle -->
        <div class="card">
            <h2>Contrôle de la Pompe</h2>
            <label class="switch">
                <input type="checkbox" id="pump-toggle">
                <span class="slider"></span>
            </label>
            <div class="info">État: <span id="pump-status">Éteinte</span></div>
            <div class="info">Mode: <span id="mode-status">Automatique</span></div>
            <button id="mode-button" class="btn-mode">Mode Manuel</button>
        </div>
    </div>

    <script>
        var gateway = `ws://${window.location.hostname}/ws`;
        var websocket;

        function initWebSocket() {
            websocket = new WebSocket(gateway);
            websocket.onopen    = onOpen;
            websocket.onclose   = onClose;
            websocket.onmessage = onMessage;
        }

        function onOpen(event) { console.log('Connexion WebSocket ouverte.'); }
        function onClose(event) {
            console.log('Connexion WebSocket fermée. Tentative de reconnexion...');
            setTimeout(initWebSocket, 2000);
        }

        function onMessage(event) {
            var data = JSON.parse(event.data);
            
            // Mise à jour Humidité
            let humidity = data.humidity.toFixed(1);
            document.getElementById('humidity-value').innerHTML = humidity + '%';
            document.getElementById('humidity-circle').style.background = `conic-gradient(var(--primary-color) ${humidity * 3.6}deg, #ecf0f1 0deg)`;

            // Mise à jour Conductivité
            document.getElementById('conductivity-value').innerHTML = data.conductivity.toFixed(2);
            document.getElementById('conductivity-status').innerHTML = data.conductivityStatus;
            let cond_percent = (data.conductivity / 5.0) * 100;
            if (cond_percent > 100) cond_percent = 100;
            document.getElementById('conductivity-bar').style.width = cond_percent + '%';
            
            // Mise à jour Contrôle Pompe
            const pumpToggle = document.getElementById('pump-toggle');
            document.getElementById('pump-status').innerHTML = data.pumpState ? 'Allumée' : 'Éteinte';
            pumpToggle.checked = data.pumpState;

            // Mise à jour Mode
            if (data.isAutomatic) {
                document.getElementById('mode-status').innerHTML = 'Automatique';
                document.getElementById('mode-button').innerHTML = 'Passer en Manuel';
                pumpToggle.disabled = true;
            } else {
                document.getElementById('mode-status').innerHTML = 'Manuel';
                document.getElementById('mode-button').innerHTML = 'Passer en Auto';
                pumpToggle.disabled = false;
            }
        }

        window.addEventListener('load', () => {
            initWebSocket();
            document.getElementById('mode-button').addEventListener('click', () => websocket.send('toggleMode'));
            document.getElementById('pump-toggle').addEventListener('click', () => websocket.send('togglePump'));
        });
    </script>
</body>
</html>
)rawliteral";


// --- FONCTIONS WEBSOCKET ---
// Gère les messages reçus du client web
void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
    AwsFrameInfo *info = (AwsFrameInfo*)arg;
    if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
        data[len] = 0;
        String message = (char*)data;
        Serial.printf("Message WebSocket reçu : %s\n", message.c_str());

        if (message == "togglePump" && !isAutomaticMode) {
            pumpState = !pumpState;
            digitalWrite(relaiPompe, pumpState ? HIGH : LOW);
        }
        if (message == "toggleMode") {
            isAutomaticMode = !isAutomaticMode;
        }
    }
}

// Gère les événements de connexion/déconnexion
void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("Client WebSocket #%u connecté depuis %s\n", client->id(), client->remoteIP().toString().c_str());
            break;
        case WS_EVT_DISCONNECT:
            Serial.printf("Client WebSocket #%u déconnecté\n", client->id());
            break;
        case WS_EVT_DATA:
            handleWebSocketMessage(arg, data, len);
            break;
        default: break;
    }
}

// Initialisation du WebSocket
void initWebSocket() {
    ws.onEvent(onEvent);
    server.addHandler(&ws);
}

// Envoie les données à tous les clients connectés en format JSON
void notifyClients() {
    String json = "{";
    json += "\"humidity\":" + String(humidity) + ",";
    json += "\"conductivity\":" + String(conductivity) + ",";
    json += "\"conductivityStatus\":\"" + conductivityStatus + "\",";
    json += "\"pumpState\":" + String(pumpState ? "true" : "false") + ",";
    json += "\"isAutomatic\":" + String(isAutomaticMode ? "true" : "false");
    json += "}";
    ws.textAll(json);
}


// --- FONCTIONS DU SYSTÈME ---

// Lit les capteurs et met à jour les variables et les LEDs d'état
void readSensors() {
    // Lecture de l'humidité
    int rawHumidity = analogRead(fcPin);
    
    // --- MODIFICATION ---
    // Conversion en pourcentage inversée :
    // Sol SEC (valeur brute HAUTE, ex: 3000) sera mappé à 100%
    // Sol HUMIDE (valeur brute BASSE, ex: 1500) sera mappé à 0%
    humidity = map(rawHumidity, HUMIDITY_WET, HUMIDITY_DRY, 0, 100);
    if (humidity < 0) humidity = 0;
    if (humidity > 100) humidity = 100;

    // Lecture de la conductivité
    int rawConductivity = analogRead(conductivitePin);
    // Conversion en mS/cm (à calibrer, plage simulée 0-5)
    conductivity = map(rawConductivity, CONDUCTIVITY_MIN, CONDUCTIVITY_MAX, 0, 500) / 100.0;
    
    // Détermination de l'état du sol basé sur la conductivité
    if (conductivity <= 0.2) {
        conductivityStatus = "Sol pauvre en nutriments";
    } else if (conductivity > 0.2 && conductivity <= 3.0) {
        conductivityStatus = "Sol fertile";
    } else {
        conductivityStatus = "Sol salin";
    }

    // Gestion des LEDs de conductivité
    if (conductivityStatus == "Sol fertile") {
        digitalWrite(ledVertePin, HIGH);
        digitalWrite(ledRougePin, LOW);
    } else if (conductivityStatus == "Sol pauvre en nutriments" || conductivityStatus == "Sol salin") {
        digitalWrite(ledVertePin, LOW);
        digitalWrite(ledRougePin, HIGH);
    } else {
        digitalWrite(ledVertePin, LOW);
        digitalWrite(ledRougePin, LOW);
    }
}

// Gère la pompe selon la logique demandée en mode automatique
void autoControlPump() {
    if(isAutomaticMode) {
        // La logique est maintenant correcte avec l'humidité inversée :
        // Si l'humidité est supérieure à 60% (sol sec), on allume la pompe.
        if (humidity > 60.0) {
            pumpState = true; 
        } 
        // Si l'humidité descend sous 20% (sol arrosé), on éteint la pompe.
        else if (humidity < 20.0) {
            pumpState = false;
        }
        // Entre 20% et 60%, l'état de la pompe reste inchangé pour éviter les démarrages/arrêts successifs.
        digitalWrite(relaiPompe, pumpState ? HIGH : LOW);
    }
}


// --- SETUP : Exécuté une seule fois au démarrage ---
void setup() {
    Serial.begin(115200);
    
    // Initialisation des pins des LEDs et du relais
    pinMode(relaiPompe, OUTPUT);
    pinMode(ledVertePin, OUTPUT);
    pinMode(ledRougePin, OUTPUT);
    pinMode(ledTemoinPin, OUTPUT);
    
    // Assurer que tout est éteint au départ
    digitalWrite(relaiPompe, LOW);
    digitalWrite(ledVertePin, LOW);
    digitalWrite(ledRougePin, LOW);
    digitalWrite(ledTemoinPin, LOW); 

    // Connexion au WiFi
    WiFi.begin(ssid, password);
    Serial.print("Connexion au WiFi...");
    while (WiFi.status() != WL_CONNECTED) {
        delay(1000);
        Serial.print(".");
    }
    Serial.println("\nConnecté !");
    Serial.print("Adresse IP: ");
    Serial.println(WiFi.localIP());

    initWebSocket();

    // Route pour servir la page web
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send_P(200, "text/html", index_html);
    });

    server.begin(); // Démarrage du serveur web
}

// --- LOOP : Exécuté en continu ---
void loop() {
    unsigned long currentMillis = millis();
    static unsigned long lastTimeSensors = 0;
    
    // Tâches à exécuter toutes les 2 secondes
    if (currentMillis - lastTimeSensors >= 2000) {
        lastTimeSensors = currentMillis;
        readSensors();
        autoControlPump();
        notifyClients();
    }
    
    // Gestion du clignotement de la LED témoin
    if (pumpState) {
        // Si la pompe est en marche, faire clignoter la LED
        if (currentMillis - previousMillisBlink >= intervalBlink) {
            previousMillisBlink = currentMillis;
            ledBlinkState = (ledBlinkState == LOW) ? HIGH : LOW;
            digitalWrite(ledTemoinPin, ledBlinkState);
        }
    } else {
        // Si la pompe est arrêtée, s'assurer que la LED est éteinte
        if (ledBlinkState == HIGH) {
            ledBlinkState = LOW;
            digitalWrite(ledTemoinPin, LOW);
        }
    }

    ws.cleanupClients(); // Maintenance des connexions WebSocket
}
