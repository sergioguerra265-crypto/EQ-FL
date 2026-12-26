# EQ FL

## Compilar en Windows (64 bits)
Opción A: instala Visual Studio 2022 (C++ de escritorio), CMake y Git. En esta carpeta:

    cmake -B build -A x64
    cmake --build build --config Release

El plugin queda en `build/EQFL_artefacts/Release/VST3/EQ FL.vst3`.

Opción B (sin instalar nada): sube la carpeta (incluida `.github`) a un repositorio de GitHub,
abre Actions > build y descarga `EQ-FL-VST3`.

macOS: `cmake -B build && cmake --build build --config Release` (genera VST3 y AU).

## Instalar
Copia la carpeta `EQ FL.vst3` a `C:\Program Files\Common Files\VST3\`.
- FL Studio: Options > Manage plugins > Find installed plugins.
- Cubase: Studio > VST Plug-in Manager > volver a escanear.

## Uso
Arrastra un punto para frecuencia/ganancia; clic derecho: tipo o desactivar; doble clic: nueva banda.
Los puntos bajo 1 kHz se editan con las perillas izquierdas; el resto, con las derechas.

## Pendiente
Botón de configuración; minimizar/cerrar los pone la ventana del DAW; icono de guardar/borrar en texto.
Licencia: JUCE tiene condiciones propias; revísalas si vas a distribuir el plugin.
