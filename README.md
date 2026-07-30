# Shining 3D Studio

Proyecto final de Computación Gráfica desarrollado en C++20 y OpenGL/FreeGLUT. Procesa las 37 capturas
ASC/RGE obtenidas con el escáner Shining 3D, aplica sus matrices de registro, reconstruye la superficie
ordenada y permite editar escenas con múltiples modelos.

## Inicio rápido

En PowerShell, desde esta carpeta:

```powershell
.\build_msys2.ps1
.\run_demo.ps1
```

La compilación usa el entorno MSYS2 UCRT64 instalado en `C:\msys64\ucrt64`. También puede compilarse
manualmente:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Reconstrucción de las capturas Shining 3D

```powershell
.\scan_reconstruct.exe assets\raw_scans assets\models\shining_scan_reconstructed.obj --stride 4 --max-edge 4 --crop-radius 42 --center-z 386
.\scan_reconstruct.exe assets\raw_scans assets\models\shining_scan_high_detail.obj --stride 2 --max-edge 2.2 --crop-radius 42 --center-z 386
.\scan_reconstruct.exe assets\raw_scans assets\models\shining_scan_clean.obj --stride 2 --max-edge 2.2 --crop-radius 42 --center-z 386 --weld 0.65 --min-support 1 --min-component 300 --keep-largest 0 --smooth 3 --rotate-x 180
.\scan_reconstruct.exe assets\raw_scans assets\models\shining_scan_regional.obj --stride 1 --max-edge 2 --crop-radius 42 --center-z 386 --weld 0.45 --min-component 500 --smooth 2 --rotate-x 180 --detail-top 0.50 --detail-max-edge 2.8 --detail-min-component 40 --detail-smooth-scale 0.15 --detail-fill-holes 24
```

Cada ASC contiene `X Y Z Nx Ny Nz`, pero esas coordenadas son locales a su captura. El RGE asociado guarda
la matriz 4×4 de registro y la coordenada de píxel de cada punto. El reconstructor transforma las 37 tomas
al sistema común y triangula los vecinos reales de la rejilla; `--max-edge` evita unir discontinuidades y
el recorte radial elimina las superficies lejanas de la mesa. También admite salida PLY.

La reconstrucción limpia fusiona vértices cercanos de las 37 vistas, elimina
caras duplicadas y fragmentos pequeños, suaviza la superficie y corrige la
orientación. Conserva todos los componentes significativos para no perder
partes separadas por huecos del escaneo, como la cabeza o las manos.

La reconstrucción regional usa dos grupos de parámetros. El cuerpo conserva
filtros estrictos, mientras que el 50% superior (cabeza y cabello) admite
aristas de hasta 2.8 mm, conserva fragmentos desde 40 caras, recibe solo el
15% del suavizado y rellena ciclos de borde de hasta 24 aristas. Así se
recuperan mechones sin reintroducir todo el ruido del fondo.

La versión rápida produce 72,774 vértices y 115,718 caras. La versión de alta resolución produce
295,239 vértices y 519,686 caras. Las mallas se centran automáticamente en el origen conservando milímetros.
Si sólo hay ASC disponibles, la herramienta conserva como alternativa el método voxel y requiere
`assets/registration/shining_transforms.txt` para alinear las capturas.

## Controles

| Acción | Control |
|---|---|
| Menú visual tipo Paint | Barra superior y panel derecho; todos los botones responden al clic |
| Seleccionar | Clic izquierdo o `Tab` |
| Mirar / cámara libre | Arrastrar clic izquierdo; `W A S D Q E`; rueda |
| Agregar primitivas | `1` cubo, `2` esfera, `3` cilindro |
| Cargar ASC/OBJ/PLY/STL | `O` |
| Transformación | `G` trasladar, `R` rotar, `S` escalar |
| Eje y aplicación | `X Y Z`, luego `+` o `-` |
| Corregir orientación | `U` voltea el seleccionado 180 grados en X |
| Duplicar / eliminar | `V` / `Supr` o `Backspace` |
| Sólido / wireframe / puntos | `M` |
| Material / textura / luz | `C` / `N` / `L` |
| Guardar / cargar escena | `F2` / `F3` |
| Exportar seleccionado | `F4` |
| Unión / intersección / diferencia | `F5` / `F6` / `F7` con el siguiente objeto |
| Reconstruir RGE/ASC por zonas | `F8` o botón `DETALLE CABELLO` |
| Animación | `Espacio` |
| Mostrar ayuda | `H` |
| Menú completo | Clic derecho |

## Requisitos del enunciado

| Requisito | Implementación |
|---|---|
| Múltiples modelos y administración de escena | `Scene`, agregar, eliminar, duplicar y selección por clic |
| Cámara libre y perspectiva | Cámara FPS, rayo de selección y `gluPerspective` |
| Gizmo | Ejes XYZ globales y sobre el objeto seleccionado |
| Traslación, rotación y escala | Matrices homogéneas TRS en `Math.hpp` |
| Iluminación | Componentes ambiente, difusa y especular |
| Materiales | Colores ambiente/difuso/especular y shininess por objeto |
| Texturas | Cargador PPM/BMP y UV plana automática |
| Sólido / wireframe | Modo por objeto, además de visualización de puntos |
| Información de modelo | Panel con vértices, caras y formato |
| Booleanas | CSG voxelizado: unión, intersección y diferencia |
| Guardar / cargar escena | Formato `.scene3d` con recursos OBJ autocontenidos |
| Escena demostrativa | Escaneo reconstruido, cubo y esfera; materiales, textura y animación |

## Formatos y bibliotecas

El código implementa directamente la lectura binaria RGE, ASC/XYZ, OBJ, PLY ASCII y STL, y la escritura OBJ/PLY.
FreeGLUT se usa únicamente para la ventana, eventos y contexto OpenGL; GLU se usa para perspectiva y
cámara. Las operaciones geométricas, matrices, registro, triangulación, selección, reconstrucción y CSG
son implementación propia.

El CSG es volumétrico y aproximado. Su resolución predeterminada (52 celdas en el eje mayor) prioriza una
respuesta interactiva; el resultado se convierte de nuevo en una malla triangulada.

## Entregables incluidos

- `Shining3DStudio.exe`: editor OpenGL compilado.
- `scan_reconstruct.exe`: reconstructor de las capturas ASC.
- `assets/models/shining_scan_reconstructed.obj`: malla rápida de demostración.
- `assets/models/shining_scan_high_detail.obj`: malla final de alta resolución.
- `assets/models/shining_scan_regional.obj`: malla de máxima calidad con parámetros especiales para cabeza y cabello.
- `assets/models/shining_scan_reconstructed.ply`: exportación en un segundo formato estándar.
- `docs/Informe_Tecnico_Shining3DStudio.pdf`: informe técnico con matriz de los 24 requisitos.
- `docs/Presentacion_Final_Shining3DStudio.pptx`: presentación final.

## Estructura

- `include/scan3d`: interfaces del núcleo y editor.
- `src`: implementación C++.
- `tools/scan_reconstruct.cpp`: reconstructor por línea de comandos.
- `assets/raw_scans`: capturas ASC y RGE entregadas por el escáner.
- `assets/registration`: copia compacta de las 37 matrices de registro.
- `assets/models`: OBJ y PLY reconstruidos.
- `assets/textures`: textura de demostración.
- `scenes`: escenas guardadas.
- `tests`: pruebas de matrices, E/S, CSG y persistencia.
- `docs`: informe técnico, presentación e imágenes de verificación.
