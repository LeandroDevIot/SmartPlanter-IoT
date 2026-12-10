# 🌱 Smart Planter IoT (Vaso Inteligente 3D)

![C++](https://img.shields.io/badge/C++-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![Qt](https://img.shields.io/badge/Qt-%23217346.svg?style=for-the-badge&logo=Qt&logoColor=white)
![Raspberry Pi](https://img.shields.io/badge/-RaspberryPi-C51A4A?style=for-the-badge&logo=Raspberry-Pi)
![IoT](https://img.shields.io/badge/IoT-000000?style=for-the-badge&logo=internet-of-things&logoColor=white)

Um sistema inteligente de irrigação (IoT) com um "Digital Twin" interativo. Este projeto embarcado utiliza um Raspberry Pi para monitorar a umidade real do solo e acionar uma bomba de água automaticamente, enquanto exibe um modelo 3D responsivo do vaso em um display touchscreen resistivo.

## 🚀 Funcionalidades

*   **Monitoramento em Tempo Real:** Leitura constante dos níveis de umidade do solo através de um sensor capacitivo/resistivo integrado via ADC.
*   **Irrigação Automatizada:** Acionamento inteligente de uma mini bomba d'água via relé quando o solo atinge níveis críticos de ressecamento.
*   **Digital Twin 3D (Qt 3D):** Uma interface gráfica nativa que renderiza um modelo 3D do vaso.
    *   **Feedback Visual:** A cor da superfície do vaso virtual muda dinamicamente (Vermelho = Seco; Verde = Úmido) em sincronia com o estado físico.
    *   **Interatividade:** Suporte a toque/caneta stylus para rotacionar (Orbit Camera) e dar zoom no modelo 3D diretamente no display do Raspberry Pi.
*   **Alta Performance (EGLFS):** Execução otimizada diretamente no framebuffer do Raspberry Pi OS Lite, dispensando interface de desktop (X11/Wayland) para máxima economia de RAM e uso dedicado da GPU.

## 🛠️ Arquitetura e Tecnologias

**Software:**
*   **Linguagem:** C++
*   **Framework UI/3D:** Qt Creator (Qt 3D, Qt3DRender, Qt3DExtras)
*   **Modelagem 3D:** Blender (Modelos exportados em `.obj` / `.glb` com topologia Low Poly e Shade Smooth)
*   **OS:** Raspberry Pi OS Lite (Headless/EGLFS)

**Hardware:**
*   Raspberry Pi (3 Model B ou 3 Model A+)
*   Display Touchscreen 3.5" (SPI/HDMI) + Stylus
*   Sensor de Umidade de Solo (com Módulo LM393)
*   Conversor Analógico-Digital (ADC como MCP3008 ou ADS1115 via I2C/SPI)
*   Módulo Relé 5V (1 Canal)
*   Mini Bomba de Água submersível + Mangueira
*   Fonte de Alimentação Estabilizada (5V / 3A)

## ⚡ Esquema de Hardware Básico

| Componente | Conexão no Raspberry Pi (GPIO) |
| :--- | :--- |
| **Relé (Bomba de Água)** | Pino Digital (Ex: GPIO 17) |
| **Módulo ADC (SDA/SCL)** | Pinos I2C (GPIO 2 e 3) ou SPI |
| **Display Touch** | Interface SPI / HDMI nativa |
| **Alimentação Geral** | 5V (Pinos 2/4) e GND (Pino 6) - *Requer fonte de 5.1V confiável* |

*Nota: O sensor de umidade é conectado à entrada analógica do módulo ADC, que por sua vez se comunica digitalmente com o Raspberry Pi.*

## ⚙️ Instalação e Configuração

**1. Preparação do Ambiente (Raspberry Pi)**
Recomenda-se o uso do Raspberry Pi OS Lite. Instale as dependências do Qt e configure os drivers de vídeo e EGLFS:
```bash
sudo apt update && sudo apt upgrade -y
sudo apt install qtbase5-dev qt5-qmake qt3d5-dev -y
```

**2. Clonando o Repositório**
```bash
git clone https://github.com/SEU-USUARIO/nome-do-repositorio.git
cd nome-do-repositorio
```

**3. Compilação (Build)**
Crie o diretório de build e compile o projeto C++:
```bash
mkdir build && cd build
qmake ../
make -j4
```

**4. Execução (EGLFS)**
Para rodar a interface em tela cheia direto no display (sem desktop):
```bash
./SmartPlanter -platform eglfs
```

## 🧠 Lógica de Multithreading
Para garantir que a interface 3D rode a 60 FPS sem engasgos durante a leitura do hardware, a arquitetura de software separa as responsabilidades:
*   **Main Thread (GUI):** Gerencia o motor do Qt 3D, controle de câmera (QOrbitCameraController) e troca de materiais (QPhongMaterial).
*   **Worker Thread (QThread):** Um loop assíncrono lê os dados via I2C/SPI e emite `Signals` com os níveis de umidade. A thread principal recebe via `Slots` e aciona o Relé e a mudança de cor do vaso.

## 🤝 Contribuição
Contribuições são bem-vindas! Sinta-se à vontade para abrir uma *Issue* relatando bugs ou enviar um *Pull Request* com melhorias no código C++ ou no modelo 3D.

## 📝 Licença
Este projeto está sob a licença MIT. Veja o arquivo [LICENSE](LICENSE) para mais detalhes.
