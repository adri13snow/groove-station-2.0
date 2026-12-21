# Groove Station (app independiente)

Secuenciador (6 pistas de batería + 2 de synth, 32 pasos, 8 patrones, 4 kits),
Finger Drum, Synth Keys y la **FX Station** (Scene, Isolate, X-Pad, Release)
aplicada sobre el sonido de Groove. Extraído de Mixxx Android 1.9.0: el motor
y los QML son los originales; solo se sustituyó lo que dependía del resto de Mixxx.

## Qué cambió respecto a Mixxx
- `src/control/`: capa mínima que sustituye a los controles de Mixxx (misma API,
  y un `Mixxx.ControlProxy` para QML), así los QML no se tocan.
- `FxStation`: sin decks. El reloj es el control `[FxStation] bpm` (botones − / +
  de la barra superior) o el TAP; `bpm_auto` arranca en 0.
- `fxstationinstruments.cpp`: lee WAV con un lector propio (antes usaba el
  decodificador de Mixxx, que admitía más formatos). Los kits van en recursos Qt.
- `src/audio/`: salida AAudio (Android, baja latencia; NO usa Oboe) o QAudioSink (escritorio).

## Arpeggiador (Synth 1 y Synth 2)

Cada pista de synth tiene su arpeggiador (sidebar al seleccionar Synth 1/2):
**ARP ON/OFF**, modo (UP, DOWN, UP-DN, RND), rate (1/4, 1/8, 1/16, 1/32),
octavas (1–3), gate (knob ARP GATE) y **LATCH** (al activarlo, el último
acorde pulsado sigue arpegiándose tras soltar las teclas). Arpegia las
teclas mantenidas en Synth Keys o el acorde de cada paso del secuenciador,
sincronizado al beat. Los ajustes se guardan **por patrón** en
`groove-patterns.json`.

## Compilar (Android)
Qt 6.8+ para Android (arm64-v8a), NDK y SDK 35. En Qt Creator: abrir
`CMakeLists.txt`, elegir el kit Android y ejecutar. Por línea de comandos:
`qt-cmake -S . -B build -DQT_ANDROID_ABIS=arm64-v8a` y `cmake --build build --target apk`.
Escritorio (solo para probar): cualquier kit Qt 6.8 con Multimedia.

## Sonidos propios
Se copian a `/storage/emulated/0/GrooveStation/Kit N` si concedes "Acceso a todos
los archivos"; si no, a la carpeta privada de la app. Solo WAV (8/16/24/32 bit o
float). Nombres con prefijo `01_`…`16_` fijan el hueco; "Recargar" los vuelve a leer.

## Importante
- **No está compilado**: se portó sin Qt ni NDK a mano. Es normal que la primera
  compilación pida algún ajuste menor (versión de Qt, manifiesto, includes).
- **Licencia de los samples**: los kits (`T_TSSW…`) parecen de un pack comercial.
  Comprueba que puedes redistribuirlos antes de publicar la app.
- Los patrones se guardan en `groove-patterns.json` (carpeta de datos de la app).
