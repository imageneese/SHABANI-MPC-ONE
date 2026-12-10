# SHABANI MPC ONE

Sampler **VST3** con cuerpo estilo **MPC 2000XL** y flujo de trabajo de **Serato Sample**, hecho a medida para **FL Studio 26 en macOS**. 100% GPLv3, construido con JUCE 8.0.15.

---

## Qué hace

| Función | Detalle |
|---|---|
| **32 pads** | 2 bancos × 16. Banco A = chops del sample; banco B = slots de stems (VOX, DRUMS, BASS, MEL) |
| **Key Lock (por defecto ON)** | Cambia la velocidad sin cambiar el tono, y el tono sin cambiar la velocidad (time-stretch propio, sin librerías externas) |
| **Key Shift por pad** | Pitch −24…+24 semitonos + afinación ±50 cents, por pad |
| **Keyboard Mode** | Todas las notas MIDI tocan el pad seleccionado en cromático (como Serato) |
| **Chop ANALYZE / SLICER / RANDOM** | 4, 8 o 16 divisiones. ANALYZE corta en los transitorios detectados; los marcadores se arrastran en la pantalla |
| **Detección de BPM y tonalidad** | Al cargar un audio analiza BPM (60–190) y escala (mayor/menor). **Siempre te pregunta la escala en pantalla** y deja preseleccionada la detectada — regla del proyecto |
| **Pantalla estilo Serato** | Waveform coloreado por bandas (graves rojo, medios verde, agudos azul), chips de cue arrastrables, playhead |
| **Stems y salidas múltiples** | Cada pad puede salir por Main u Out 2–5 (5 pares estéreo) para mezclarlos en el mixer de FL Studio |
| **Por pad** | Ganancia, pan, ataque, release, filtro lowpass, velocidad, reverse, Hold (gate), Loop, reverse |
| **Extras** | Quantize a beat del host, Mono, BPM Sync al tempo de FL Studio, guardado completo en el proyecto de FL Studio (los paths de samples se recargan solos) |

---

## Cómo conseguir el plugin (.vst3)

### Opción A — descargarlo (recomendada)
1. Entra al repositorio en GitHub → pestaña **Releases** → descarga `SHABANI-MPC-ONE-VST3-macOS.zip`.
2. Se genera automáticamente en cada cambio del código (macOS universal: Intel + Apple Silicon). También hay builds para Windows y Linux.

### Opción B — compilarlo tú
```bash
git clone https://github.com/imageneese/SHABANI-MPC-ONE.git
cd SHABANI-MPC-ONE
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
# el .vst3 queda en build/SHABANI_MPC_ONE_artefacts/Release/VST3/
```
La primera vez descarga JUCE 8.0.15 automáticamente.

---

## Instalación en macOS (FL Studio 26)

1. Copia la carpeta **`SHABANI MPC ONE.vst3`** a:
   `~/Library/Audio/Plug-Ins/VST3/`
2. Si macOS dice que es de un "desarrollador no identificado" (el build va firmado ad-hoc), en Terminal:
   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"SHABANI MPC ONE.vst3"
   ```
3. Abre FL Studio → menú **Plugins** → **Manage plugins** → botón **Find installed plugins** (rescan).
4. Actívalo y añádelo a un canal (es un *instrumento/synth*: recibe MIDI de la Piano Roll o de tu controlador).

---

## Uso rápido

1. **Cargar audio**: arrastra un WAV/MP3/FLAC/AIFF a la pantalla (o pulsa `LOAD`). Máx. 5 minutos.
2. **Escala**: al terminar el análisis aparece el aviso **TONALIDAD (KEY / ESCALA)**. Si detectó la escala te la deja marcada — confirma con `APLICAR`, o elige otra. El botón `KEY: --` de abajo cicla la tonalidad; `BPM --` reabre el aviso.
3. **Chop**: pulsa `ANALYZE`, `SLICER` o `RANDOM` (con `DIV 4/8/16`). Los chips numerados de la pantalla se **arrastran** para mover el corte.
4. **Tocar**: clic en los pads o notas MIDI **36–51** (banco A) y **52–67** (banco B). `KBD` activa Keyboard Mode cromático sobre el pad seleccionado.
5. **Ajustar un pad**: selecciónalo y gira los 9 knobs de la franja inferior de la pantalla (PITCH, TUNE, LEVEL, PAN, ATK, REL, FILT, SPEED, OUT). El dial grande `DATA` ajusta el último knob tocado (`CUR +/−` para moverse entre knobs).
6. **Key Lock**: encendido por defecto. ON = el tempo y el tono son independientes; OFF = modo MPC clásico (tono y velocidad enlazados, como pisar los discos).
7. **Stems**: en FL Studio, clic derecho sobre el clip de audio → **Extract stems from audio** (FL 21.2+). Arrastra cada stem a un pad del **banco B** (arrastra el archivo encima del pad; pad con punto naranja = stem propio). En el knob `OUT` eliges la salida (Out 2–5) y en el mixer de FL Studio los recibes como pistas separadas.

---

## Publicarlo en GitHub (una sola vez)

```bash
# 1. Crea el repo vacío en https://github.com/new  (nombre: SHABANI-MPC-ONE, público, SIN readme inicial)
# 2. Desde la carpeta del proyecto:
git remote add origin https://github.com/imageneese/SHABANI-MPC-ONE.git
git push -u origin main
```
Al subir, **GitHub Actions compila automáticamente macOS/Windows/Linux** y publica todo en *Releases* (release `latest` que se actualiza solo en cada cambio). Los tests DSP (23 comprobaciones: key shift, key lock, tonalidad, BPM, chopping, voz) corren en cada build.

---

## Tests y estructura

```
Source/Core/    DSP puro C++17 (shift granular, análisis, voz) — verificado por tests
Source/         PluginProcessor + PluginEditor (JUCE 8.0.15)
Tests/          test_dsp.cpp — 23 checks (g++ -std=c++17 -O2 -I Source/Core Tests/test_dsp.cpp)
```

## Licencia

GPLv3 (compatible con JUCE GPLv3). SHABANI MPC ONE — hecho a medida.
