


<h1 align='center'>LED-Color Shoot Game</h1>

## Sobre:
Este repositório aborda um projeto de um jogo de tiro com cores feito para ser visualizado em uma fita de LED. O código foi feito para `ESP32` e você pode ver o esquema de montagem e as peças a seguir.

https://github.com/user-attachments/assets/c427eed5-bf29-4468-b082-ce800f015c08

## 1. Lista de Componentes:

* `ESP32`: Modelo utilizado: ESP32-wroom-32
    * Considere um cabo USB para conectar na fonte de energia do ESP32. Verifique o tipo de cabo adequado para a entrada (USB-C, micro-USB, etc...) do seu ESP32.

* `Fita de LED Endereçavel`: Modelo utilizado: WS2812 RGB - 5V
    - **ATENÇÃO**: A fita de LED deve ser **obrigatoriamente ENDEREÇÁVEL**. Fitas de LED comuns não funcionarão nesse projeto, portanto, atente-se a esse detalhe ao comprar e garanta com que seja endereçavel.
      
    - **Quantidade de LEDs (`NUM_LEDS`)**: O projeto vem configurado com `126` LEDs por padrão em `game.ino` (`#define NUM_LEDS 126`). Se a sua fita tiver outro tamanho, altere esse valor antes de fazer o `Upload`.

* `Controle de PS4`: Utilizei um Controle de PS4 paralelo, mas **aparentemente** o projeto também aceita outros controles que tenham suporte a conexão com bluetooth. Não garanto o suporte a outros modelos de controle pois não testei nenhum outro.

* `Protoboard`: Modelo utilizado: Protoboard 830 Pontos Breadboard

* `1 Resistor 330 ohms - 1/4w`

* `1 Capacitor Eletrolítico 1000uf X 16v`

* `Jumpers`:
    * 2 Cabos Fêmea-Macho,
    * 3 Cabos Macho-Macho

* `Fonte 5V`: No projeto, eu mesmo criei a fonte com:
    - `Cabeça-Fonte de Carregador`: O comum e não o de carregamento rápido.
    - `Cabo USB`: Cortei a ponta que não se conectava com a `Cabeça-Fonte do Carregador` separando os fios internos:
        - Fio Vermelho( 5V )
        - Fio Preto ( GND )
        - Demais fios não são utilizados, pode isolá-los.

## 2. Esquema do Circuito:

<img src="media/esquema.png">

* ATENÇÃO:
    - Confira a configuração de `NUM_LEDS` (e demais parâmetros como `LED_PIN` e `BRIGHTNESS`) no arquivo [`game.ino`](game.ino).
    - Se atente as polaridades do capacitor no protoboard.
    - A imagem do `Esp32` não está 100% fiel, portanto atente-se ao nome dos pinos e não à posição.
        * ESP32:
            - Fio Marrom = D18
            - Fio Preto = GND
    - Recomendo ligar o `Esp32` antes de conectar o `Cabo USB Desencapado ou Fonte 5V própria` na energia.

## 3. Como colocar o código no Esp32:

1. Baixe e instale o `Arduino IDE` no seu computador.

2. Inicie o programa e vá em `File` -> `Preferences`.

3. Procure por `Additional boards manager URLs:` e clique no botão ao lado da caixa de texto desse campo.

4. Cole as seguintes URLs uma embaixo da outra e clique em `OK`:

- https://espressif.github.io/arduino-esp32/package_esp32_index.json

- https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json

- https://raw.githubusercontent.com/ricardoquesada/esp32-arduino-lib-builder/master/bluepad32_files/package_esp32_bluepad32_index.json

5. Em `Boards Manager`, procure e instale os 3 itens a seguir:

- Arduino AVR Boards - *by Arduino*
- esp32_bluepad_32 - *by Ricardo Quesada*
- esp32 - *by Espressif Systems*

6. Conecte o `Esp32` no seu computador usando um cabo USB adequado. - *Verifique se a placa vai ligar e se o computador reconheceu a conexão.*

7. Clique no campo retangular com um desenho de USB, ao lado dos botões de `Verify`, `Upload` e `Start Debugging`.

8. Com o campo aberto, vá em `Select other board and port...`

9. Procure por `ESP32 Dev Module` e clique nele. Após isso, aperte `OK`.

10. Com todos os passos anteriores executados corretamente, baixe o código `game.ino` presente nesse repositório.

11. No `Arduino IDE`, vá em `File` -> `Open` e selecione o arquivo baixado (`game.ino`).

12. Ao abrir o arquivo com o código corretamente, clique em `Verify`.

13. Caso tudo esteja correto, clique em `Upload`. Ao finalizar o processo corretamente, o código já estará gravado no seu `ESP32`

## 4. Como conectar o controle:

1. Grave o código no ESP32 corretamente, conforme as instruções do tópico anterior `3. Como colocar o código no Esp32:`

2. Conecte(Não ligue à energia ainda) o circuito conforme mostrado no tópico `2. Esquema do Circuito:`

3. Conecte o `ESP32`, com o código já gravado, em uma fonte de energia(No caso do esquema apresentado aqui, um cabo USB próprio para a placa).

4. Conecte a fonte de energia(`Cabeça de Carregador + Cabo USB desencapado` ou `Fonte Própria` ) à energia.

5. Verifique se a `Fita de LED` ligou corretamente.

6. Caso tudo esteja ligado corretamente e você esteja usando um `Controle de PS4`, ative seu modo bluetooth apertando os botões `PS` ( Que tem o simbolo da Sony ) e o botão `Share` ao mesmo tempo e segure até o controle começar a piscar 2 vezes bem rápido e repetir esse comportamento periodicamente.

7. Com o Bluetooth do controle ligado, o ESP32 fará a conexão automaticamente(caso o controle não faça pareamento com outro dispositivo antes disso).

8. Clique em algum botão para iniciar o jogo.

## 5. Como funciona o jogo?

A lógica é simples: apertar a cor correspondente ao inimigo que está vindo em sua direção. Fiz o projeto pensando nas cores dos botões de PlayStation, portanto é possível ter um bom desempenho logo de começo caso já esteja acostumado com esse detalhe.

- **Sem disparo múltiplo:** não dá para sair apertando vários botões ao mesmo tempo — há um bloqueio rápido para impedir isso.
  
- **Pontuação no fim:** quando a partida acaba, os LEDs verdes mostram a sua pontuação (número de inimigos abatidos).

- **3 Vidas**: Após ser atingido pelo inimigo 3 vezes, a partida acaba.
