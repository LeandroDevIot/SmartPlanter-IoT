# SmartPlanter3D 🌱

![C++](https://img.shields.io/badge/C++-17-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![Qt](https://img.shields.io/badge/Qt-6-41CD52?style=for-the-badge&logo=qt&logoColor=white)
![ESP32](https://img.shields.io/badge/ESP32-IoT-E7352C?style=for-the-badge&logo=espressif&logoColor=white)
![MQTT](https://img.shields.io/badge/MQTT-Protocol-660066?style=for-the-badge)
![SQLite](https://img.shields.io/badge/SQLite-Database-003B57?style=for-the-badge&logo=sqlite&logoColor=white)

## 📌 Sobre o projeto

O **SmartPlanter3D** é um sistema IoT para monitoramento e controle de um cultivo em vaso inteligente, desenvolvido com C++, Qt 6, ESP32, MQTT e SQLite.

A aplicação desktop apresenta uma interface 3D para acompanhar as condições ambientais do cultivo, visualizar dados dos sensores e gerenciar as informações da planta e suas fases de desenvolvimento.

O ESP32 realiza a leitura dos sensores, controla a irrigação automaticamente e recebe da aplicação Qt as informações referentes ao cultivo e à fase atual da planta.

O projeto utiliza um Raspberry Pi como servidor local para hospedar o broker MQTT, permitindo a comunicação entre o ESP32 e a aplicação desktop.

## 🚀 Funcionalidades

- Monitoramento da temperatura do ar utilizando DHT11.
- Monitoramento da umidade relativa do ar.
- Leitura analógica da umidade do solo.
- Controle automático da irrigação por meio de módulo relé.
- Comunicação bidirecional entre ESP32 e aplicação Qt via MQTT.
- Envio dos dados dos sensores para a aplicação desktop.
- Envio do identificador do cultivo e da fase atual ao ESP32.
- Persistência local no ESP32 dos identificadores do cultivo e da fase utilizando Preferences (NVS).
- Visualização 3D do vaso e do ambiente de cultivo.
- Gráfico de eventos de acionamento da bomba.
- Cadastro e gerenciamento de plantas e cultivos utilizando SQLite.
- Gerenciamento das fases de desenvolvimento da planta.
- Interface em tela cheia.

## 🏗️ Arquitetura do sistema

O sistema utiliza o Raspberry Pi para hospedar o broker Mosquitto. Tanto o ESP32 quanto a aplicação Qt se conectam ao broker, permitindo a troca de mensagens MQTT.

```text
                 RASPBERRY PI
                Broker Mosquitto
                       |
                       | MQTT
              +--------+--------+
              |                 |
              v                 v
            ESP32           Aplicação Qt 6
              |                 |
         +----+----+            |
         |         |            v
      Sensores   Relés        SQLite
```

### Fluxo de comunicação

1. O ESP32 realiza a leitura dos sensores ambientais.
2. Os dados são publicados pelo ESP32 nos tópicos MQTT.
3. A aplicação Qt recebe as informações e atualiza os indicadores e gráficos.
4. A aplicação consulta o banco SQLite para identificar o cultivo ativo e sua fase atual.
5. A aplicação publica os identificadores do cultivo e da fase atual para o ESP32.
6. O ESP32 recebe a configuração e armazena os identificadores na memória não volátil (NVS), utilizando a biblioteca Preferences.

## 🛠️ Tecnologias utilizadas

### Aplicação desktop

- C++17
- Qt 6
- Qt Widgets
- Qt 3D
- Qt Charts
- Qt MQTT
- Qt SQL
- SQLite

### Firmware ESP32

- Arduino Framework
- ESP32
- Wi-Fi
- MQTT com PubSubClient
- ArduinoJson
- DHT Sensor Library
- Preferences (NVS) para persistência dos dados na memória não volátil do ESP32

### Comunicação

- Protocolo MQTT
- Broker Mosquitto
- Raspberry Pi como servidor local

### Recursos gráficos

- Modelos 3D no formato OBJ
- Texturas e imagens utilizadas na interface

## 📡 Comunicação MQTT

O sistema utiliza o broker Mosquitto hospedado no Raspberry Pi.

**Endereço do broker:**

```text
IP: 10.42.0.1
Porta: 1883
```

### Tópicos publicados pelo ESP32

| Tópico | Descrição |
|---|---|
| `smartplanter/umidade_ar` | Umidade relativa do ar |
| `smartplanter/temperatura_ar` | Temperatura do ar |
| `smartplanter/umidade_solo` | Leitura analógica do sensor de solo |
| `smartplanter/estado_bomba` | Estado atual da bomba de irrigação |

### Tópico recebido pelo ESP32

| Tópico | Descrição |
|---|---|
| `smartplanter/cultivo/fase` | Recebe os identificadores do cultivo e da fase atual |

### Exemplo de mensagem JSON

A aplicação Qt envia ao ESP32 uma mensagem no seguinte formato:

```json
{
  "cultivo_id": 2,
  "fase_id": 1
}
```

O ESP32 interpreta os valores recebidos e armazena os identificadores utilizando Preferences (NVS).

Essa persistência permite recuperar a última configuração recebida após uma reinicialização do microcontrolador.

## 🌡️ Monitoramento e irrigação

O firmware utiliza os seguintes sensores e componentes:

| Componente | Função | GPIO |
|---|---|---|
| DHT11 | Temperatura e umidade do ar | GPIO 4 |
| Sensor de umidade do solo | Leitura analógica do solo | GPIO 34 |
| Módulo relé | Controle da bomba de irrigação | GPIO 26 |

### Lógica de irrigação

O firmware utiliza dois limites para controlar a irrigação:

| Condição | Ação |
|---|---|
| Leitura menor ou igual a 630 | Solicita irrigação |
| Leitura maior ou igual a 680 | Finaliza a irrigação |
| Leitura entre os limites | Mantém o estado anterior |

A diferença entre os limites cria uma histerese, evitando acionamentos repetitivos quando a leitura oscila próxima ao ponto de decisão.

**Atenção:** a lógica de acionamento configurada no firmware utiliza nível baixo (`LOW`) para ligar o relé e nível alto (`HIGH`) para desligar. O comportamento físico deverá ser validado durante os testes de hardware.

Os limites apresentados são valores iniciais de desenvolvimento e precisam ser calibrados conforme o sensor e o substrato utilizados.

## 🗄️ Banco de dados

A aplicação utiliza SQLite para armazenar informações relacionadas às plantas, cultivos e fases de desenvolvimento.

O caminho do banco de dados é configurado pela aplicação durante sua inicialização e pode ser ajustado conforme o ambiente de execução.

Entre as principais tabelas utilizadas estão:

- `plantas`
- `cultivos`
- `fases_planta`
- `historico_fases_cultivo`
- `parametros_fase`

O banco de dados permite acompanhar o cultivo ativo e registrar o histórico de evolução entre as fases de desenvolvimento da planta.

## 💻 Executando a aplicação Qt

### Requisitos

- Qt 6.8 ou versão compatível.
- Qt Creator.
- Compilador C++17 compatível.
- Sistema de build configurado pelo projeto.
- Módulos Qt utilizados pela aplicação, incluindo Qt 3D, Qt Charts, Qt MQTT e Qt SQL.

### Passos

1. Clone o repositório:

```bash
git clone https://github.com/LeandroDevIot/SmartPlanter-IoT.git
```

2. Abra o arquivo `SmartPlanter3D.pro` no Qt Creator.
3. Configure um Kit compatível com Qt 6.
4. Verifique a configuração de conexão com o broker MQTT.
5. Compile e execute a aplicação.

## 🔌 Configuração do firmware ESP32

### Requisitos

- Arduino IDE.
- Placa ESP32 configurada na Arduino IDE.
- Bibliotecas:
  - DHT Sensor Library
  - PubSubClient
  - ArduinoJson

A biblioteca Preferences faz parte do suporte do ESP32 no Arduino Framework.

### Configurações de rede

No firmware, configure os dados da rede Wi-Fi e do broker MQTT:

```cpp
const char* ssid = "smartplanter";
const char* password = "";

const char* mqtt_server = "10.42.0.1";
const int mqtt_port = 1883;
```

### Passos

1. Abra o arquivo `FirmwareESP32/SmartPlanterESP32/SmartPlanterESP32.ino`.
2. Confira as configurações de Wi-Fi e MQTT.
3. Selecione a placa ESP32 correta.
4. Compile e envie o firmware para o ESP32.

O firmware realiza a conexão com o Wi-Fi e o broker MQTT, publica os dados dos sensores periodicamente e tenta restabelecer a conexão MQTT quando necessário.

## 📁 Estrutura do projeto

```text
SmartPlanter3D/
│
├── FirmwareESP32/
│   └── SmartPlanterESP32/
│       └── SmartPlanterESP32.ino
│
├── main.cpp
├── mainwindow.cpp
├── mainwindow.h
├── mainwindow.ui
│
├── mqttclient.cpp
├── mqttclient.h
│
├── plantarepository.cpp
├── plantarepository.h
│
├── vaso.obj
├── areia.obj
├── fundo_cultivo.png
├── recursos.qrc
│
└── SmartPlanter3D.pro
```

## 🔮 Melhorias futuras

- Integração do controle de temperatura por meio de ventilação.
- Implementação de parâmetros específicos para cada fase do cultivo.
- Evolução do controle de irrigação conforme a fase de desenvolvimento da planta.
- Registro histórico de dados ambientais.
- Melhorias na visualização de gráficos e indicadores.
- Tratamento de falhas de comunicação e mecanismos de recuperação.
- Calibração dos sensores e validação experimental do sistema.

## 👨‍💻 Desenvolvedor

Desenvolvido como projeto de estudo e aplicação prática de conceitos de:

- Desenvolvimento C++ e Qt.
- Sistemas embarcados com ESP32.
- Internet das Coisas (IoT).
- Comunicação MQTT.
- Banco de dados SQLite.
- Integração entre software e hardware.
