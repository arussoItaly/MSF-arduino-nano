## MSF-arduino-nano
# Un progetto completo di ricevitore per il segnale di tempo di MSF su 60 kHz da Anthorn con Arduino nano #

<img width="300" height="175" alt="Prototipo senza scatola" src="images/Prototipo.png" />

<img width="300" height="181" alt="Risultato finale senza scatola" src="images/Prototipo2.png" />

### Componenti:
  - Arduino Nano
  - Modulo ricevitore su 60 kHz RCC02
  - Schermo OLED da 0.96 pollici SSD1306

  - (*opzionale*) led per visualizzare la ricezione del segnale + resistenza da 220 ohm per il led
  - (*opzionale*) bottone per abilitare/disabilitare il led

  - filtro anti-disturbo da applicare all'entrata del modulo RC8000
    - 100 nF ceramico multistrato
    - 10 µF elettrolitico
    
    <img width="80" height="47" alt="Filtro antidisturbo" src="images/FiltroAntidisturbo.png" />
```
Arduino Nano
(3.3V) ------+-----------------+--------> VCC (RCC002)
             |                 |
            [+]               ---  100 nF (Ceramico Multistrato)
       10 µF (Elettrolitico)  ---  (Filtra disturbi ad alta freq.)
            [-]                |
             |                 |
(GND) -------+-----------------+--------> GND (RCC02)
  ```


  - (*opzionale ma consigliato*) RTC per mantenere l'ora corretta quando non è ricevuto il segnale di MSF, in quanto il clock interno dell'Arduino Nano può perdere fino 6 secondi ogni 15 minuti (dipende dal tipo di clone e dalla temperatura).
  Nel codice è presente una impostazione per calcolare l'ora locale rispetto all'ora UTC in modo da mostrarla a video.
  
    - integrato RTC DS1302
    - quarzo da 32768
<pre style="font-family: monospace; white-space: pre; overflow-x: auto;">
DS1302 visto dall'alto, con la tacca in alto:

                             TACCA
                          +----+----+
              Pin 8 — VCC1│         │ Pin 1 — VCC2 => 5V Arduino
Arduino D4 <= Pin 7 — CLK │         │ Pin 2 — X1 --+
                          │ DS1302  │              | Quarzo 32,768 kHz
Arduino D5 <= Pin 6 — DAT │         │ Pin 3 — X2 --+  
Arduino D6 <= Pin 5 — RST │         │ Pin 4 — GND => Arduino GND
                          +---------+
</pre>

<img width="100" height="145" alt="Collegamenti DS1302" src="images/DS1302.png" />

Esistono anche dei moduli RTC completi basati sul DC1302 che prevedono anche una batteria tampone che però non ho utilizzato perché occupano troppo spazio nella piccola scatola che ho scelto di utilizzare.

<img width="80" height="45" alt="Modulo RTC già pronto" src="images/ModuloRTC.png" />

  - (*opzionale*) resistenza da 330 ohm per aumentare la corrente assorbita da utilizzare caso in cui si alimenti il tutto con un power bank (che si spengono automaticamente quando il carico è troppo basso).

Nel codice è presente una sezione di configurazioni in modo da cambiare il comportamento e disabilitare/abilitare RTC, resistenza, led, ecc.

### Collegamenti con Arduino Nano

#### Modulo RCC02

<img width="150" height="291" alt="Collegamenti modulo RCC02" src="images/ModuloRCC02.png" />

Posizionamento delle uscite 
Modulo visto da sotto (si individua a sinistra la scritta VDD) e poi proseguendo verso destra P e T

<img width="150" height="73" alt="Collegamenti modulo RCC02" src="images/CollegamentoRCC02.png" />

VDD GND P T

  - GND => GND Arduino
  - VDD => +3.3 V Arduino
  - P => PON per accendere e spegnere il modulo D8 Arduino
  - T => uscita dati D2 Arduino

#### Schermo OLED

  - GND => GND Arduino
  - SDA => A4 Arduino
  - SCL => A5 Arduino
  - VCC => 5V Arduino

#### Bottone (opzionale)
  - GND
  - D9 Arduino

#### Led (opzionale)
  - GND
  - Resistenza 220 ohm => D3 Arduino

#### RTC (opzionale ma altamente consigliato MSF si riceve solo la notte in Italia)
  - CLK (pin 7) => D4 Arduino
  - DAT (pin 6) => D5 Arduino
  - RST (pin 5) => D6 Arduino 
   
  - VCC (pin 1) => 5V Arduino

  - X1 (pin 2) => piedino quarzo
  - X2 (pin 3) => piedino quarzo

  - GND (pin 4) => GND Arduino
                                       
#### Resistenza di carico 330 ohm (opzionale)
  - GND
  - D7 Arduino

### Consigli e note

Se si alimenta l'Arduino Nano con un alimentatore per evitare disturbi è consigliato mettere lungo il cavetto di alimentazione una ferrite, altrimenti esistono anche cavi usb con la ferrite già integrata.

<img width="80" height="139" alt="Ferrite antidisturbo posta sul cavo" src="images/FerriteAntidisturbo.png" />    <img width="283" height="139" alt="Cavo con ferrite antidisturbo già pronto" src="images/CavoConFerrite.png" />

Non mettere il modulo MSF vicino all'Arduino o allo schermo fanno interferenza, io ho messo il modulo con l'antenna ad almeno 10 cm di distanza dalla scatola con Arduino e OLED.

Io ho utilizzato un pezzo di tubo di plastica di quelli utilizzati per impianti elettrici  (sezione 6 mm) ed ho messo al suo interno il modulo RCC02 con applicato il filtro anti-disturbo e l'antenna in ferrite (come da immagine), in modo da tenere sia l'antenna in ferrite che il modulo di ricezione lontani dalla scatola contenente lo schermo e l'Arduino.

L'antenna in ferrite del modulo RCC02 è direzionale e va orientata correttamente verso il trasmettitore MSF per ricevere il segnale.

<img width="200" height="201" alt="Mpdulo RCC02 e orientamento antenna" src="images/OrientamentoFerrite_RCC02.png" />

**La scatola**

<img width="300" height="225" alt="Risultato finale" src="images/RisultatoFinale.png" />

Io ho comprato il progetto di stampa 3D di questa scatola (costa pochi euro):

[Universal ESP32/Arduino Nano holder with display OLED 0.96"](https://cults3d.com/en/3d-model/gadget/universal-esp32-arduino-nano-holder-with-display-oled-0-96)

Per il led ed il bottone che sono opzionali ho praticato due buchi nella scatola, ed ho praticato un foro di uscita per i cavi di collegamento del modulo di ricezione del segnale di MSF.

La scatola è piccola ed è molto precisa quindi ho scelto di utilizzare per i collegamenti interni dei fili piuttosto piccoli da 30AWG (diametro del conduttore circa 0,25 mm).

A seconda delle dimensioni del clone, che può variare di pochi millimetri, ci sono due possibilità di alloggiamento:

* Opzione 1
  
Togliere il fermo previsto nel caso in cui la scatola sia utilizzata per un ESP32 e limare leggermente l'Arduino nano in modo da inserirlo nel fermo.

<img width="124" height="200" alt="Montaggio dentro la scatola togliere il fermo per ESP32" src="images/Scatola.png" /> <img width="131" height="200" alt="Montaggio dentro la scatola  limare la scheda" src="images/ScatolaInserimentoArduino.png" />

* Opzione 2
  
Alloggiare l'Arduino capovolto: in questo caso però l'alloggiamento sarà un po' lasco e si dovrà fissarlo meglio per evitare che si sposti inserendo e togliendo l'usb.

Per centrare esattamente l'uscita USBC dell'Arduino con il foro della scatola ho messo sotto l'Arduino un piccolo spessore di gomma e fissato ai lati l'Arduino con degli spessori in legno.

<img width="300" height="185" alt="Montaggio dentro la scatola 1" src="images/Montaggio1.png" />
<img width="229" height="185" alt="Montaggio dentro la scatola 2" src="images/Montaggio2.png" />

Esiste anche una scatola alternativa che può essere acquistata su Ebay ([LCD OLED 0.96" Case Housing enclosure custodia Display Arduino Raspberry BOX](https://ebay.io/m/1QIHY1)) che per ospitare l'Arduino nano richiede delle piccole modifiche: si deve praticare un foro per l'alimentazione dell'Arduino e si deve limare leggermente l'interno della scatola dall'altro lato per poter inserire l'Arduino all'interno perché l'alloggiamento è leggermente troppo piccolo.

<img width="300" height="190" alt="Altra scatola alternativa" src="images/ScatolaAlternativa.png" />

### Librerie esterne da installare
Per compilare e utilizzare correttamente il progetto è necessario installare alcune librerie aggiuntive tramite Arduino IDE.

- **Adafruit GFX Library** – Adafruit  
  Libreria grafica di base per la gestione del display OLED.  
  https://github.com/adafruit/Adafruit-GFX-Library

- **Adafruit SSD1306** – Adafruit  
  Gestione del display OLED SSD1306 tramite interfaccia I²C.  
  https://github.com/adafruit/Adafruit_SSD1306

- **Adafruit BusIO** – Adafruit  
  Necessaria per alcune funzionalità di comunicazione hardware.  
  https://github.com/adafruit/Adafruit_BusIO
  
- **TimeLib (Time)** – Paul Stoffregen  
  Gestione di ora, minuti, secondi, data e calendario.  
  https://github.com/PaulStoffregen/Time

- **Rtc by Makuna** – Makuna (opzionale, solo se si usa l'RTC: nel codice direttiva `RTC_ON`)  
  Gestione del modulo RTC DS1302.  
  https://github.com/Makuna/Rtc

**Note**
Il segnale di MSF è ricevibile nel Nord Italia solo di notte, a Venezia si riceve tutte le notti (a volte in maniera continua e stabile) se la propagazione non è disturbata dal vento solare.

Ho incluso anche il codice del primo prototipo che è meno complesso perché ha solo la decodifica del segnale, il led ed il display oled.
