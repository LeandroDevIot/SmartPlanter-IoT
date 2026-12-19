#include <DHT.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>


//Wifi do raspberry
const char* ssid = "smartplanter";
const char* password = "";

//Servidor MQTT
const char* mqtt_server = "10.42.0.1";
const int mqtt_port = 1883;

void receberMensagemMQTT(char* topico, byte* payload, unsigned int tamanho);

Preferences preferencias;

//Client MQTT
WiFiClient espClient;
PubSubClient client(espClient);// Dados do cultivo recebidos pelo MQTT
int cultivoIdAtual = 0;
int faseIdAtual = 0;


#define PINO_DHT 4
#define PINO_SOLO 34
#define PINO_RELE 26

#define LIMITE_SECO 630
#define LIMITE_UMIDO 680

#define TIPO_DHT DHT11

DHT dht(PINO_DHT, TIPO_DHT);

void setup() {
  
   Serial.begin(115200);

    preferencias.begin("smartplanter", false);

    int cultivoSalvo = preferencias.getInt("cultivo_id", 0);
    int faseSalva = preferencias.getInt("fase_id", 0);

    cultivoIdAtual = cultivoSalvo;
    faseIdAtual = faseSalva;

    Serial.println("Configuracao recuperada da memoria");

    Serial.print("Cultivo: ");
    Serial.println(cultivoIdAtual);

    Serial.print("Fase: ");
    Serial.println(faseIdAtual);


    dht.begin();
    analogReadResolution(12);
    Serial.println("SmartPlanter iniciado!");

    pinMode(PINO_RELE, OUTPUT);
    digitalWrite(PINO_RELE, LOW);


    //conectando no wifi do rasp
    WiFi.begin(ssid, password);

    Serial.print("Conectando no wifi");

    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.print(".");
    }

    Serial.println();
    Serial.println("Wi-fi conectado!");

    Serial.print("IP do esp32: ");
    Serial.println(WiFi.localIP());

    client.setServer(mqtt_server, mqtt_port);
    client.setCallback(receberMensagemMQTT);

    conectarMQTT();
}

void loop() {
  // put your main code here, to run repeatedly:
  
  enviandoParaMqtt();


}


void conectarMQTT(){
  while (!client.connected()) {
    Serial.print("Conectando ao MQTT....");
    if(client.connect("ESP32_SmartPlanter")){
      Serial.println("conectado!");
      client.subscribe("smartplanter/cultivo/fase");
      Serial.println("Inscrito no topico de fases do cultivo!");
    }else{
      Serial.print("Falha. Estado: ");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

void leituraSensores (){
  float umidade = dht.readHumidity();
  float temperatura = dht.readTemperature();
  int leituraDoSolo = analogRead(PINO_SOLO);

  if(isnan(umidade) || isnan(temperatura)){
    Serial.println("Erro ao ler o DTH11!");
  }else{
    Serial.print("Umidade do ar ");
    Serial.print(umidade);
    Serial.println(" %");

    Serial.print("Temperatura ");
    Serial.print(temperatura);
    Serial.println(" C");
  }

  Serial.print("Leitura bruta do solo: ");
  Serial.print(leituraDoSolo);
  Serial.print("----------------------------------------------");

}



void enviandoParaMqtt(){
  if(!client.connected()){
    conectarMQTT();
  }

  client.loop();

  float umidade = dht.readHumidity();
  float temperatura = dht.readTemperature();

  int leituraDoSolo = analogRead(PINO_SOLO);

  //controla automaticamente a irrigação
  controlarIrrigacao(leituraDoSolo);

  if(!isnan(umidade) && !isnan(temperatura)){
    char buffer[20];

    // umdidade do ar    
    snprintf(buffer, sizeof(buffer), "%.2f", umidade);
    client.publish("smartplanter/umidade_ar", buffer);

    // Temperatura
    snprintf(buffer, sizeof(buffer), "%.2f", temperatura);
    client.publish("smartplanter/temperatura_ar", buffer);

    // Umidade do solo (leitura bruta)
    snprintf(buffer, sizeof(buffer), "%d", leituraDoSolo);
    client.publish("smartplanter/umidade_solo", buffer);

    Serial.println("Dados enviados via MQTT!");

    Serial.print("Umidade do ar: ");
    Serial.println(umidade);

    Serial.print("Temperatura: ");
    Serial.println(temperatura);

    Serial.print("Leitura do solo: ");
    Serial.println(leituraDoSolo);

  }

  delay(2000);

}




void controlarIrrigacao(int leituraSolo) {

    static bool irrigando = false;

    if (!irrigando && leituraSolo <= LIMITE_SECO) {

        irrigando = true;
        digitalWrite(PINO_RELE, LOW);
        publicarEstadoBomba(true);
        Serial.println("SOLO SECO - IRRIGACAO LIGADA");

    }

    else if (irrigando && leituraSolo >= LIMITE_UMIDO) {

        irrigando = false;
        digitalWrite(PINO_RELE, HIGH);
        publicarEstadoBomba(false);
        Serial.println("SOLO UMIDO - IRRIGACAO DESLIGADA");

    }
}


void publicarEstadoBomba(bool ligada) {
    const char* estado = ligada ? "LIGADA" : "DESLIGADA";

    client.publish("smartplanter/estado_bomba", estado, true);

    Serial.print("Estado da bomba publicado: ");
    Serial.println(estado);
}



void receberMensagemMQTT(
    char* topico,
    byte* payload,
    unsigned int tamanho
) {

    Serial.println();
    Serial.println("Mensagem MQTT recebida!");

    Serial.print("Topico: ");
    Serial.println(topico);

    StaticJsonDocument<128> documento;

    DeserializationError erro =
        deserializeJson(documento, payload, tamanho);

    if (erro) {
        Serial.print("Erro ao interpretar JSON: ");
        Serial.println(erro.c_str());
        return;
    }

    if (String(topico) == "smartplanter/cultivo/fase") {

        cultivoIdAtual = documento["cultivo_id"] | 0;
        faseIdAtual = documento["fase_id"] | 0;

        if (cultivoIdAtual <= 0 || faseIdAtual <= 0) {
            Serial.println("Dados de cultivo invalidos!");
            return;
        }

        preferencias.putInt("cultivo_id", cultivoIdAtual);
        preferencias.putInt("fase_id", faseIdAtual);

        Serial.println("Configuracao salva na memoria");

        Serial.println("Configuracao de cultivo recebida!");

        Serial.print("ID do cultivo: ");
        Serial.println(cultivoIdAtual);

        Serial.print("ID da fase: ");
        Serial.println(faseIdAtual);
    }
}