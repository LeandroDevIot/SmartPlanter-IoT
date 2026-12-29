#include <DHT.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <math.h>

// =====================================================
// SMARTPLANTER - FIRMWARE ESP32
// Bomba: GPIO26 | Cooler: GPIO27
// DHT11: GPIO4 | Sensor de solo: GPIO34
// Reles ativos em LOW (confirmado no teste do cooler)
// =====================================================

// ---------------- WIFI ----------------
const char* ssid = "smartplanter";
const char* password = "";

// ---------------- MQTT ----------------
const char* mqtt_server = "10.42.0.1";
const int mqtt_port = 1883;

const char* TOPICO_UMIDADE_AR       = "smartplanter/umidade_ar";
const char* TOPICO_TEMPERATURA      = "smartplanter/temperatura_ar";
const char* TOPICO_UMIDADE_SOLO     = "smartplanter/umidade_solo";
const char* TOPICO_ESTADO_BOMBA     = "smartplanter/estado_bomba";
const char* TOPICO_ESTADO_COOLER    = "smartplanter/estado_cooler";
const char* TOPICO_FASE             = "smartplanter/cultivo/fase";

// ---------------- OBJETOS ----------------
Preferences preferencias;
WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(4, DHT11);

// ---------------- PINOS ----------------
#define PINO_DHT       4
#define PINO_SOLO      34
#define PINO_RELE      26
#define RELE_COOLER    27

// ---------------- SENSOR DE SOLO ----------------
#define LIMITE_SECO    630
#define LIMITE_UMIDO   680
#define QUANTIDADE_LEITURAS_SOLO 10
#define INTERVALO_ENTRE_LEITURAS 10

// ---------------- CONTROLE DO COOLER ----------------
// Ligar acima de 30 °C e desligar em 28 °C ou menos.
const float TEMP_LIGAR_COOLER    = 30.0;
const float TEMP_DESLIGAR_COOLER = 28.0;
const int MAX_FALHAS_DHT_CONSECUTIVAS = 5;

// ---------------- TEMPORIZADORES ----------------
const unsigned long INTERVALO_LEITURA        = 2000;
const unsigned long INTERVALO_RECONEXAO_WIFI = 5000;
const unsigned long INTERVALO_RECONEXAO_MQTT = 5000;

// Irrigação em pulsos com pausa para a água penetrar na terra antes de reavaliar
const unsigned long TEMPO_PULSO_IRRIGACAO    = 3000;   // 3 s de jato d'água por pulso
const unsigned long TEMPO_PAUSA_ABSORCAO     = 20000;  // 20 s de pausa para absorção no solo

// ---------------- ESTADO ----------------
int cultivoIdAtual = 0;
int faseIdAtual = 0;

bool irrigando = false;
bool emPausaAbsorcao = false;
bool coolerLigado = false;
int falhasDhtConsecutivas = 0;

unsigned long ultimaLeitura = 0;
unsigned long ultimaTentativaWiFi = 0;
unsigned long ultimaTentativaMQTT = 0;
unsigned long inicioPulsoBomba = 0;
unsigned long inicioPausaAbsorcao = 0;

// ---------------- PROTOTIPOS ----------------
void gerenciarConexoes();
void iniciarWiFi();
void tentarConectarMQTT();
void executarCicloSensores();
void verificarTemporizadorIrrigacao();
int lerUmidadeSolo();
void controlarIrrigacao(int leituraSolo);
void desligarBomba(const char* motivo, bool iniciarPausa = false);
void controlarCooler(float temperatura);
void desligarCooler(const char* motivo);
void publicarEstadoBomba(bool ligada);
void publicarEstadoCooler(bool ligado);
void receberMensagemMQTT(char* topico, byte* payload, unsigned int tamanho);

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("========================================");
  Serial.println("       SMARTPLANTER - ESP32");
  Serial.println("========================================");

  // Inicializa saídas em estado desligado antes do restante do setup.
  pinMode(PINO_RELE, OUTPUT);
  digitalWrite(PINO_RELE, HIGH);

  pinMode(RELE_COOLER, OUTPUT);
  digitalWrite(RELE_COOLER, HIGH);

  irrigando = false;
  coolerLigado = false;

  // Recupera o último cultivo recebido.
  preferencias.begin("smartplanter", false);
  cultivoIdAtual = preferencias.getInt("cultivo_id", 0);
  faseIdAtual = preferencias.getInt("fase_id", 0);

  // Evita aceitar uma fase sem um cultivo válido.
  if (cultivoIdAtual <= 0 || faseIdAtual <= 0) {
    cultivoIdAtual = 0;
    faseIdAtual = 0;
  }

  Serial.print("Cultivo salvo: ");
  Serial.println(cultivoIdAtual);
  Serial.print("Fase salva: ");
  Serial.println(faseIdAtual);

  dht.begin();
  analogReadResolution(12);
  pinMode(PINO_SOLO, INPUT);

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(receberMensagemMQTT);
  client.setBufferSize(256);

  iniciarWiFi();
}

// =====================================================
// LOOP (NÃO-BLOQUEANTE: CONTROLE CONTINUA MESMO SEM REDE)
// =====================================================
void loop() {
  gerenciarConexoes();

  if (client.connected()) {
    client.loop();
  }

  verificarTemporizadorIrrigacao();
  executarCicloSensores();
}

// =====================================================
// WIFI E MQTT (RECONEXÃO NÃO-BLOQUEANTE)
// =====================================================
void iniciarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);
  ultimaTentativaWiFi = millis();
  Serial.println("Iniciando conexao Wi-Fi...");
}

void tentarConectarMQTT() {
  if (WiFi.status() != WL_CONNECTED || client.connected()) {
    return;
  }

  Serial.print("Conectando ao MQTT...");
  if (client.connect("ESP32_SmartPlanter")) {
    Serial.println(" conectado!");

    bool inscrito = client.subscribe(TOPICO_FASE);
    Serial.print("Inscricao no topico de fases: ");
    Serial.println(inscrito ? "OK" : "FALHA");

    publicarEstadoBomba(irrigando);
    publicarEstadoCooler(coolerLigado);
  } else {
    Serial.print(" Falha MQTT. Estado: ");
    Serial.println(client.state());
  }
}

void gerenciarConexoes() {
  unsigned long agora = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (agora - ultimaTentativaWiFi >= INTERVALO_RECONEXAO_WIFI) {
      ultimaTentativaWiFi = agora;
      Serial.println("Wi-Fi desconectado. Tentando reconectar...");
      WiFi.disconnect();
      WiFi.begin(ssid, password);
    }
    return;
  }

  if (!client.connected()) {
    if (agora - ultimaTentativaMQTT >= INTERVALO_RECONEXAO_MQTT) {
      ultimaTentativaMQTT = agora;
      tentarConectarMQTT();
    }
  }
}

// =====================================================
// LEITURA DO SENSOR DE SOLO (MÉDIA)
// =====================================================
int lerUmidadeSolo() {
  long somaLeituras = 0;

  for (int i = 0; i < QUANTIDADE_LEITURAS_SOLO; i++) {
    somaLeituras += analogRead(PINO_SOLO);
    delay(INTERVALO_ENTRE_LEITURAS);
  }

  return somaLeituras / QUANTIDADE_LEITURAS_SOLO;
}

// =====================================================
// PUBLICAÇÃO DOS ESTADOS DOS ATUADORES
// =====================================================
void publicarEstadoBomba(bool ligada) {
  if (!client.connected()) return;

  const char* estado = ligada ? "LIGADA" : "DESLIGADA";
  bool publicado = client.publish(TOPICO_ESTADO_BOMBA, estado, true);

  Serial.print("Estado da bomba: ");
  Serial.print(estado);
  Serial.print(" | MQTT: ");
  Serial.println(publicado ? "OK" : "FALHA");
}

void publicarEstadoCooler(bool ligado) {
  if (!client.connected()) return;

  const char* estado = ligado ? "LIGADO" : "DESLIGADO";
  bool publicado = client.publish(TOPICO_ESTADO_COOLER, estado, true);

  Serial.print("Estado do cooler: ");
  Serial.print(estado);
  Serial.print(" | MQTT: ");
  Serial.println(publicado ? "OK" : "FALHA");
}

// =====================================================
// CONTROLE AUTOMÁTICO DA IRRIGAÇÃO (PULSO + PAUSA DE ABSORÇÃO)
// =====================================================
void desligarBomba(const char* motivo, bool iniciarPausa) {
  if (irrigando) {
    irrigando = false;
    digitalWrite(PINO_RELE, HIGH);
    Serial.print("BOMBA DESLIGADA: ");
    Serial.println(motivo);
    publicarEstadoBomba(false);
  }
  if (iniciarPausa) {
    emPausaAbsorcao = true;
    inicioPausaAbsorcao = millis();
  } else {
    emPausaAbsorcao = false;
  }
}

void verificarTemporizadorIrrigacao() {
  unsigned long agora = millis();

  // Encerra o jato após TEMPO_PULSO_IRRIGACAO e entra na pausa para a água penetrar na terra
  if (irrigando && (agora - inicioPulsoBomba >= TEMPO_PULSO_IRRIGACAO)) {
    desligarBomba("pulso concluido - aguardando absorcao no solo", true);
  }

  // Libera nova avaliação quando a pausa de absorção terminar
  if (emPausaAbsorcao && (agora - inicioPausaAbsorcao >= TEMPO_PAUSA_ABSORCAO)) {
    emPausaAbsorcao = false;
    Serial.println("PAUSA DE ABSORCAO CONCLUIDA - PRONTO PARA REAVALIAR SOLO");
  }
}

void controlarIrrigacao(int leituraSolo) {
  // Sem cultivo ativo, manter a bomba desligada e resetar pausa.
  if (cultivoIdAtual <= 0 || faseIdAtual <= 0) {
    desligarBomba("nenhum cultivo/fase ativo", false);
    return;
  }

  // Se o solo já atingiu umidade suficiente durante o pulso, desliga imediatamente.
  if (irrigando && leituraSolo >= LIMITE_UMIDO) {
    desligarBomba("solo umido atingido", true);
    return;
  }

  // Durante a pausa de absorção, não aciona a bomba para dar tempo da água penetrar na terra.
  if (emPausaAbsorcao) {
    unsigned long restanteSeg = (TEMPO_PAUSA_ABSORCAO - (millis() - inicioPausaAbsorcao)) / 1000;
    Serial.print("Aguardando absorcao no solo (");
    Serial.print(restanteSeg);
    Serial.println("s restantes)");
    return;
  }

  // Solo seco e fora da pausa: inicia um pulso controlado de irrigação.
  if (!irrigando && leituraSolo <= LIMITE_SECO) {
    irrigando = true;
    inicioPulsoBomba = millis();
    digitalWrite(PINO_RELE, LOW);

    Serial.println("SOLO SECO - PULSO DE IRRIGACAO LIGADO (3s)");
    publicarEstadoBomba(true);
  }
}

// =====================================================
// CONTROLE AUTOMÁTICO DO COOLER
// =====================================================
void desligarCooler(const char* motivo) {
  if (coolerLigado) {
    coolerLigado = false;
    digitalWrite(RELE_COOLER, HIGH);
    Serial.print("COOLER DESLIGADO: ");
    Serial.println(motivo);
    publicarEstadoCooler(false);
  }
}

void controlarCooler(float temperatura) {
  // Sem cultivo/fase recebidos, não aplicar controle associado ao cultivo.
  if (cultivoIdAtual <= 0 || faseIdAtual <= 0) {
    desligarCooler("nenhum cultivo/fase ativo");
    return;
  }

  // Histerese: liga acima do limite superior e desliga no inferior.
  if (!coolerLigado && temperatura >= TEMP_LIGAR_COOLER) {
    coolerLigado = true;
    digitalWrite(RELE_COOLER, LOW);
    Serial.println("TEMPERATURA ELEVADA - COOLER LIGADO");
    publicarEstadoCooler(true);
  }
  else if (coolerLigado && temperatura <= TEMP_DESLIGAR_COOLER) {
    coolerLigado = false;
    digitalWrite(RELE_COOLER, HIGH);
    Serial.println("TEMPERATURA NORMALIZADA - COOLER DESLIGADO");
    publicarEstadoCooler(false);
  }
}

// =====================================================
// LEITURA DOS SENSORES E PUBLICAÇÃO MQTT
// =====================================================
void executarCicloSensores() {
  if (millis() - ultimaLeitura < INTERVALO_LEITURA) return;
  ultimaLeitura = millis();

  Serial.println();
  Serial.println("========== SENSORES ==========");

  // Sensor de solo e irrigação (sempre executa, mesmo offline)
  int leituraDoSolo = lerUmidadeSolo();

  Serial.print("Leitura media do solo: ");
  Serial.println(leituraDoSolo);

  controlarIrrigacao(leituraDoSolo);

  if (client.connected()) {
    char bufferSolo[20];
    snprintf(bufferSolo, sizeof(bufferSolo), "%d", leituraDoSolo);

    bool publicadoSolo = client.publish(TOPICO_UMIDADE_SOLO, bufferSolo);
    Serial.print("Publicacao umidade solo: ");
    Serial.println(publicadoSolo ? "OK" : "FALHA");
  }

  // DHT11: só controlar temperatura quando a leitura for válida.
  float umidade = dht.readHumidity();
  float temperatura = dht.readTemperature();

  if (isnan(umidade) || isnan(temperatura)) {
    falhasDhtConsecutivas++;
    Serial.print("ERRO: Falha na leitura do DHT11 (");
    Serial.print(falhasDhtConsecutivas);
    Serial.println(" consecutivas)!");

    if (falhasDhtConsecutivas >= MAX_FALHAS_DHT_CONSECUTIVAS) {
      desligarCooler("falhas consecutivas na leitura do DHT11");
    }
  } else {
    falhasDhtConsecutivas = 0;

    Serial.print("Umidade do ar: ");
    Serial.print(umidade);
    Serial.println(" %");

    Serial.print("Temperatura: ");
    Serial.print(temperatura);
    Serial.println(" C");

    if (client.connected()) {
      char buffer[20];

      snprintf(buffer, sizeof(buffer), "%.2f", umidade);
      bool publicadoUmidade = client.publish(TOPICO_UMIDADE_AR, buffer);

      snprintf(buffer, sizeof(buffer), "%.2f", temperatura);
      bool publicadoTemperatura = client.publish(TOPICO_TEMPERATURA, buffer);

      Serial.print("Publicacao umidade ar: ");
      Serial.println(publicadoUmidade ? "OK" : "FALHA");

      Serial.print("Publicacao temperatura: ");
      Serial.println(publicadoTemperatura ? "OK" : "FALHA");
    }

    controlarCooler(temperatura);
  }

  Serial.println("==============================");
}

// =====================================================
// RECEBIMENTO DA FASE/CULTIVO PELO MQTT
// =====================================================
void receberMensagemMQTT(char* topico, byte* payload, unsigned int tamanho) {
  Serial.println();
  Serial.println("Mensagem MQTT recebida!");
  Serial.print("Topico: ");
  Serial.println(topico);

  if (String(topico) != TOPICO_FASE) return;

  StaticJsonDocument<128> documento;
  DeserializationError erro = deserializeJson(documento, payload, tamanho);

  if (erro) {
    Serial.print("Erro ao interpretar JSON: ");
    Serial.println(erro.c_str());
    return;
  }

  int novoCultivoId = documento["cultivo_id"] | 0;
  int novaFaseId = documento["fase_id"] | 0;

  // Mensagem com IDs zero representa ausência de cultivo ativo.
  if (novoCultivoId == 0 || novaFaseId == 0) {
    cultivoIdAtual = 0;
    faseIdAtual = 0;

    preferencias.putInt("cultivo_id", 0);
    preferencias.putInt("fase_id", 0);

    Serial.println("Nenhum cultivo ativo. Dados anteriores removidos da memoria.");

    desligarBomba("cultivo encerrado ou removido");
    desligarCooler("cultivo encerrado ou removido");
    return;
  }

  if (novoCultivoId < 0 || novaFaseId < 0) {
    Serial.println("Dados de cultivo invalidos!");
    return;
  }

  cultivoIdAtual = novoCultivoId;
  faseIdAtual = novaFaseId;

  preferencias.putInt("cultivo_id", cultivoIdAtual);
  preferencias.putInt("fase_id", faseIdAtual);

  Serial.println("Configuracao de cultivo salva na memoria!");
  Serial.print("ID do cultivo: ");
  Serial.println(cultivoIdAtual);
  Serial.print("ID da fase: ");
  Serial.println(faseIdAtual);
}
