"""Genera el informe técnico final del proyecto en PDF."""

from __future__ import annotations

import os
from pathlib import Path

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    Image,
    KeepTogether,
    LongTable,
    PageBreak,
    Paragraph,
    SimpleDocTemplate,
    Spacer,
    Table,
    TableStyle,
)


ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "docs" / "Informe_Tecnico_Shining3DStudio.pdf"
PREVIEW = ROOT / "docs" / "images" / "model_preview_high_detail.png"

NAVY = colors.HexColor("#071322")
BLUE = colors.HexColor("#3D8DFF")
PALE_BLUE = colors.HexColor("#D8EFFB")
TEXT = colors.HexColor("#172033")
MUTED = colors.HexColor("#59616F")
LIGHT = colors.HexColor("#F1F4F7")
RULE = colors.HexColor("#B8C0CA")
WHITE = colors.white


def register_fonts():
    regular = Path("C:/Windows/Fonts/arial.ttf")
    bold = Path("C:/Windows/Fonts/arialbd.ttf")
    if regular.exists() and bold.exists():
        pdfmetrics.registerFont(TTFont("ReportSans", str(regular)))
        pdfmetrics.registerFont(TTFont("ReportSans-Bold", str(bold)))
        return "ReportSans", "ReportSans-Bold"
    return "Helvetica", "Helvetica-Bold"


FONT, FONT_BOLD = register_fonts()


def p(text, style):
    return Paragraph(text, style)


styles = getSampleStyleSheet()
styles.add(ParagraphStyle(
    name="ReportTitle", fontName=FONT_BOLD, fontSize=29, leading=33,
    textColor=WHITE, alignment=TA_LEFT, spaceAfter=16,
))
styles.add(ParagraphStyle(
    name="CoverSubtitle", fontName=FONT, fontSize=14, leading=20,
    textColor=PALE_BLUE, alignment=TA_LEFT,
))
styles.add(ParagraphStyle(
    name="H1Custom", fontName=FONT_BOLD, fontSize=20, leading=24,
    textColor=NAVY, spaceBefore=8, spaceAfter=12, keepWithNext=True,
))
styles.add(ParagraphStyle(
    name="H2Custom", fontName=FONT_BOLD, fontSize=13.5, leading=17,
    textColor=BLUE, spaceBefore=12, spaceAfter=7, keepWithNext=True,
))
styles.add(ParagraphStyle(
    name="BodyCustom", fontName=FONT, fontSize=10.2, leading=15.2,
    textColor=TEXT, alignment=TA_LEFT, spaceAfter=8,
))
styles.add(ParagraphStyle(
    name="SmallCustom", fontName=FONT, fontSize=8.2, leading=11,
    textColor=MUTED, spaceAfter=4,
))
styles.add(ParagraphStyle(
    name="BulletCustom", fontName=FONT, fontSize=10, leading=14.5,
    leftIndent=14, firstLineIndent=-8, bulletIndent=5, textColor=TEXT, spaceAfter=5,
))
styles.add(ParagraphStyle(
    name="CalloutCustom", fontName=FONT_BOLD, fontSize=11.5, leading=16,
    textColor=NAVY, spaceAfter=0,
))
styles.add(ParagraphStyle(
    name="CodeCustom", fontName="Courier", fontSize=8.2, leading=11,
    textColor=colors.HexColor("#DDEAF4"), backColor=NAVY,
    borderPadding=9, leftIndent=0, rightIndent=0, spaceAfter=8,
))
styles.add(ParagraphStyle(
    name="TableHead", fontName=FONT_BOLD, fontSize=8.2, leading=10,
    textColor=WHITE,
))
styles.add(ParagraphStyle(
    name="TableBody", fontName=FONT, fontSize=7.7, leading=9.4,
    textColor=TEXT,
))
styles.add(ParagraphStyle(
    name="RefCustom", fontName=FONT, fontSize=8.7, leading=12.5,
    textColor=TEXT, leftIndent=12, firstLineIndent=-12, spaceAfter=6,
))


def header_footer(canvas, doc):
    page = canvas.getPageNumber()
    width, height = A4
    canvas.saveState()
    if page == 1:
        canvas.setFillColor(NAVY)
        canvas.rect(0, 0, width, height, fill=1, stroke=0)
        canvas.setFillColor(BLUE)
        canvas.rect(0, height - 1.1 * cm, width, 1.1 * cm, fill=1, stroke=0)
    else:
        canvas.setStrokeColor(RULE)
        canvas.setLineWidth(0.4)
        canvas.line(1.7 * cm, height - 1.35 * cm, width - 1.7 * cm, height - 1.35 * cm)
        canvas.setFont(FONT_BOLD, 8)
        canvas.setFillColor(MUTED)
        canvas.drawString(1.7 * cm, height - 1.05 * cm, "SHINING 3D STUDIO · INFORME TÉCNICO")
        canvas.setFont(FONT, 8)
        canvas.drawRightString(width - 1.7 * cm, 0.95 * cm, f"Página {page}")
        canvas.setFillColor(BLUE)
        canvas.circle(1.35 * cm, height - 1.06 * cm, 0.08 * cm, fill=1, stroke=0)
    canvas.restoreState()


def heading(text, level=1):
    return p(text, styles["H1Custom" if level == 1 else "H2Custom"])


def body(text):
    return p(text, styles["BodyCustom"])


def bullet(text):
    return p(f"• {text}", styles["BulletCustom"])


def metric_cards(values):
    cells = []
    for value, label in values:
        cells.append(p(
            f'<font color="#3D8DFF" size="17"><b>{value}</b></font><br/>'
            f'<font color="#172033" size="9">{label}</font>',
            styles["CalloutCustom"],
        ))
    table = Table([cells], colWidths=[5.55 * cm] * len(cells), rowHeights=[2.4 * cm])
    table.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), LIGHT),
        ("BOX", (0, 0), (-1, -1), 0.5, RULE),
        ("INNERGRID", (0, 0), (-1, -1), 0.5, WHITE),
        ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
        ("LEFTPADDING", (0, 0), (-1, -1), 12),
        ("RIGHTPADDING", (0, 0), (-1, -1), 10),
    ]))
    return table


def data_table(headers, rows, widths, repeat=True, font_size=7.7):
    head_style = ParagraphStyle(
        "DynamicHead", parent=styles["TableHead"], fontSize=font_size, leading=font_size + 2,
    )
    body_style = ParagraphStyle(
        "DynamicBody", parent=styles["TableBody"], fontSize=font_size, leading=font_size + 2,
    )
    data = [[p(str(cell), head_style) for cell in headers]]
    data += [[p(str(cell), body_style) for cell in row] for row in rows]
    table_cls = LongTable if repeat else Table
    table = table_cls(data, colWidths=widths, repeatRows=1 if repeat else 0, hAlign="LEFT")
    table.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), NAVY),
        ("TEXTCOLOR", (0, 0), (-1, 0), WHITE),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("GRID", (0, 0), (-1, -1), 0.35, RULE),
        ("ROWBACKGROUNDS", (0, 1), (-1, -1), [WHITE, LIGHT]),
        ("LEFTPADDING", (0, 0), (-1, -1), 5),
        ("RIGHTPADDING", (0, 0), (-1, -1), 5),
        ("TOPPADDING", (0, 0), (-1, -1), 5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 5),
    ]))
    return table


def section_break(story, title):
    story.extend([PageBreak(), heading(title), Spacer(1, 0.1 * cm)])


def build_story():
    story = []

    story.extend([
        Spacer(1, 3.4 * cm),
        p("COMPUTACIÓN GRÁFICA · PROYECTO FINAL", styles["CoverSubtitle"]),
        Spacer(1, 0.5 * cm),
        p("Sistema de Digitalización<br/>y Edición de Modelos 3D", styles["ReportTitle"]),
        Spacer(1, 0.5 * cm),
        p(
            "Implementación C++20 y OpenGL para reconstruir las capturas del escáner "
            "Shining 3D y editar escenas tridimensionales completas.",
            styles["CoverSubtitle"],
        ),
        Spacer(1, 5.3 * cm),
        p("<b>Informe técnico</b><br/>Arequipa, julio de 2026", styles["CoverSubtitle"]),
        PageBreak(),
        heading("Contenido"),
        body(
            "El documento sigue las diez secciones obligatorias del enunciado y agrega anexos "
            "de cumplimiento, compilación y estructura de entrega."
        ),
    ])
    contents = [
        ("1", "Introducción"),
        ("2", "Objetivos"),
        ("3", "Fundamentos teóricos"),
        ("4", "Tecnología de escaneo utilizada"),
        ("5", "Metodología"),
        ("6", "Arquitectura del sistema"),
        ("7", "Desarrollo del editor"),
        ("8", "Resultados obtenidos"),
        ("9", "Conclusiones"),
        ("10", "Referencias bibliográficas"),
        ("A", "Matriz de cumplimiento de requisitos"),
        ("B", "Compilación y demostración"),
        ("C", "Estructura de la entrega"),
    ]
    toc = Table(
        [[p(n, styles["CalloutCustom"]), p(name, styles["BodyCustom"])] for n, name in contents],
        colWidths=[1.2 * cm, 14.8 * cm],
    )
    toc.setStyle(TableStyle([
        ("LINEBELOW", (0, 0), (-1, -1), 0.25, RULE),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("TOPPADDING", (0, 0), (-1, -1), 7),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 7),
    ]))
    story.extend([toc])

    section_break(story, "1. Introducción")
    story.extend([
        body(
            "La digitalización tridimensional convierte mediciones de un objeto físico en una "
            "representación computacional que puede visualizarse, transformarse y reutilizarse. "
            "Este proyecto integra el ciclo completo: adquisición con un escáner Shining 3D, "
            "fusión de las capturas, reconstrucción de una malla y edición interactiva mediante OpenGL."
        ),
        body(
            "El material entregado contiene 37 capturas en ASC y RGE. Los ASC almacenan posición y "
            "normal; cada RGE conserva además la matriz de registro y la coordenada de píxel de cada "
            "muestra. En total se procesaron 4,245,781 puntos. El reconstructor aplica las 37 matrices, "
            "triangula la cuadrícula ordenada y exporta modelos OBJ y PLY."
        ),
        body(
            "El segundo componente es un editor de escenas en C++20. Administra varios objetos, "
            "permite selección por rayo, cámara libre, proyección en perspectiva, transformaciones "
            "homogéneas, materiales, texturas, modos sólido/wireframe/puntos, operaciones booleanas "
            "y persistencia autocontenida de la escena."
        ),
        Spacer(1, 0.3 * cm),
        metric_cards([
            ("37", "capturas RGE registradas"),
            ("4,245,781", "puntos con normal"),
            ("C++20", "núcleo y editor OpenGL"),
        ]),
    ])

    section_break(story, "2. Objetivos")
    story.extend([
        heading("2.1 Objetivo general", 2),
        body(
            "Diseñar e implementar un sistema reproducible para reconstruir, visualizar y editar "
            "el objeto digitalizado con el escáner Shining 3D, integrando los conceptos principales "
            "del curso de Computación Gráfica."
        ),
        heading("2.2 Objetivos específicos", 2),
        bullet("Interpretar ASC/RGE, sus matrices de registro, posiciones, normales y tabla ordenada."),
        bullet("Fusionar las 37 vistas en una superficie triangulada y exportarla en formatos estándar."),
        bullet("Administrar múltiples objetos y proporcionar selección, creación, eliminación y duplicado."),
        bullet("Implementar cámara libre, perspectiva y gizmo de ejes coordenados."),
        bullet("Aplicar traslación, rotación y escala mediante matrices homogéneas."),
        bullet("Configurar iluminación ambiente, difusa y especular, además de materiales editables."),
        bullet("Aplicar texturas y alternar sólido, wireframe y puntos."),
        bullet("Ejecutar unión, intersección y diferencia entre mallas."),
        bullet("Guardar y cargar escenas completas y ofrecer una escena demostrativa."),
        heading("2.3 Criterio de éxito", 2),
        body(
            "El proyecto se considera completo cuando compila, supera las pruebas del núcleo, "
            "reconstruye los datos reales y ofrece una ruta visible de demostración para cada requisito."
        ),
    ])

    section_break(story, "3. Fundamentos teóricos")
    story.extend([
        heading("3.1 Nube de puntos y normales", 2),
        body(
            "Una nube de puntos aproxima una superficie por muestras discretas p=(x,y,z). La normal "
            "n=(nx,ny,nz) describe la orientación local y se utiliza tanto para iluminación como para "
            "la interpretación de la superficie. Las capturas ASC y RGE incluyen ambas magnitudes."
        ),
        heading("3.2 Registro y triangulación ordenada", 2),
        body(
            "Cada RGE contiene una transformación rígida que lleva su captura local al sistema común. "
            "Después de transformar posiciones y normales, la tabla de píxeles permite recuperar "
            "vecinos sobre la rejilla del sensor. Cada celda válida se divide por la diagonal más corta; "
            "se descartan triángulos cuyas aristas exceden el umbral para no unir discontinuidades."
        ),
        p(
            "p_global = R p_local + t &nbsp;&nbsp;&nbsp; "
            "n_global = normalize(R n_local)",
            styles["CalloutCustom"],
        ),
        Spacer(1, 0.25 * cm),
        heading("3.3 Transformaciones homogéneas", 2),
        body(
            "Cada objeto conserva posición, rotación y escala. La matriz de modelo se construye como "
            "M = T · Rz · Ry · Rx · S. El uso de coordenadas homogéneas permite representar las tres "
            "transformaciones con una única matriz 4×4 y combinarla con la vista y la proyección."
        ),
        heading("3.4 Cámara y perspectiva", 2),
        body(
            "La cámara se representa por posición, yaw y pitch. A partir de ellos se calculan los "
            "vectores forward, right y up. La proyección perspectiva usa campo de visión, relación de "
            "aspecto y planos de recorte. La selección genera un rayo por píxel y busca la intersección "
            "más cercana con las cajas delimitadoras transformadas."
        ),
        heading("3.5 Iluminación y materiales", 2),
        body(
            "El modelo de compatibilidad de OpenGL combina contribuciones ambiente, difusa y especular. "
            "Cada objeto define reflectancia ambiente, difusa y especular, además del exponente de "
            "brillo (shininess). Las normales se normalizan después de aplicar transformaciones."
        ),
        heading("3.6 Texturas y coordenadas UV", 2),
        body(
            "El editor lee PPM y BMP de 24 bits. Cuando un modelo no posee UV, genera una proyección "
            "plana sobre XZ. OpenGL interpola las coordenadas y modula el resultado con la iluminación."
        ),
        heading("3.7 Operaciones booleanas", 2),
        body(
            "Para mantener una implementación propia y controlable, el CSG convierte cada malla a una "
            "rejilla sólida. La superficie se rasteriza, el exterior se obtiene mediante flood fill y "
            "los conjuntos ocupados se combinan con unión, intersección o diferencia. El resultado se "
            "convierte nuevamente a triángulos. Es una aproximación volumétrica, no un CSG exacto."
        ),
    ])

    section_break(story, "4. Tecnología de escaneo utilizada")
    story.extend([
        heading("4.1 Shining 3D EinScan SP V2", 2),
        body(
            "El equipo seleccionado corresponde a la familia EinScan SP V2, un escáner fijo de luz "
            "blanca estructurada. La ficha del fabricante indica precisión de una toma de hasta "
            "0.05 mm, separación entre puntos de 0.17 a 0.20 mm y exportación a OBJ, STL, ASC, PLY "
            "y 3MF. También ofrece alineamiento por geometría, marcadores y mesa giratoria."
        ),
        data_table(
            ["Parámetro", "Dato del fabricante", "Uso en el proyecto"],
            [
                ("Principio", "Luz blanca estructurada", "Captura fija del objeto"),
                ("Precisión", "≤ 0.05 mm por toma", "Base para detalle geométrico"),
                ("Distancia entre puntos", "0.17–0.20 mm", "Muestreo original"),
                ("Campo de una toma", "200 × 150 mm", "Vistas parciales"),
                ("Formatos", "OBJ, STL, ASC, PLY, 3MF", "Entrada ASC/RGE; salida OBJ/PLY"),
            ],
            [4.3 * cm, 5.1 * cm, 7.0 * cm],
            repeat=False,
            font_size=8.5,
        ),
        Spacer(1, 0.35 * cm),
        heading("4.2 Datos efectivamente recibidos", 2),
        body(
            "El archivo comprimido contiene 37 pares de captura y sus archivos de registro. Los ASC "
            "guardan los puntos locales; los RGE añaden matrices 4x4, normales y coordenadas de píxel. "
            "La reconstrucción corrige la alineación con esas matrices y recorta el fondo radial de la "
            "mesa, conservando la región central del objeto."
        ),
        metric_cards([
            ("37", "matrices aplicadas"),
            ("4,245,781", "puntos registrados"),
            ("RGE", "topología ordenada"),
        ]),
        heading("4.3 Justificación", 2),
        body(
            "La tecnología cumple la restricción de que el modelo de demostración provenga del "
            "proceso de escaneo del equipo. El código no inventa una geometría sustituta: procesa "
            "directamente las 37 capturas entregadas."
        ),
    ])

    section_break(story, "5. Metodología")
    story.extend([
        heading("5.1 Flujo de trabajo", 2),
        data_table(
            ["Etapa", "Entrada", "Proceso", "Salida"],
            [
                ("1. Inventario", "RAR y PDF", "Verificar requisitos y formatos", "37 ASC/RGE"),
                ("2. Lectura", "RGE binario", "Puntos, normales, píxeles y Mat4", "4,245,781 muestras"),
                ("3. Registro", "Puntos locales", "p'=Rp+t para cada captura", "Sistema común"),
                ("4. Superficie", "Rejilla de píxeles", "Vecindad, corte de aristas y recorte", "Malla indexada"),
                ("5. Exportación", "Mesh", "Escritores propios", "OBJ y PLY"),
                ("6. Edición", "Modelos estándar", "Escena OpenGL interactiva", ".scene3d / OBJ"),
                ("7. Verificación", "Código y modelos", "CMake, CTest y previsualización", "Entrega reproducible"),
            ],
            [2.7 * cm, 3.4 * cm, 6.6 * cm, 4.0 * cm],
            repeat=False,
            font_size=7.8,
        ),
        Spacer(1, 0.35 * cm),
        heading("5.2 Parámetros de reconstrucción", 2),
        body(
            "Se generaron dos niveles desde la misma topología registrada. La versión rápida toma un "
            "punto cada cuatro píxeles y produce 72,774 vértices / 115,718 caras. La versión final usa "
            "stride 2 y produce 295,239 vértices / 519,686 caras. Ambas recortan el fondo a 42 mm del eje."
        ),
        data_table(
            ["Versión", "Stride", "Arista máx.", "Vértices", "Caras", "Uso"],
            [
                ("Rápida", "4 px", "4.0 mm", "72,774", "115,718", "Editor y demo"),
                ("Alta resolución", "2 px", "2.2 mm", "295,239", "519,686", "Entrega final"),
            ],
            [3.3 * cm, 2.2 * cm, 2.6 * cm, 2.7 * cm, 2.7 * cm, 3.2 * cm],
            repeat=False,
            font_size=8.3,
        ),
        heading("5.3 Complejidad y decisiones", 2),
        body(
            "La lectura y transformación escalan linealmente con el número de puntos. Un unordered_map "
            "indexa cada coordenada de píxel seleccionada y permite consultar las cuatro esquinas de "
            "una celda en tiempo promedio constante. La geometría conserva la superficie medida y "
            "evita la apariencia cúbica de la reconstrucción voxel inicial."
        ),
        heading("5.4 Reproducibilidad", 2),
        p(
            r".\scan_reconstruct.exe assets\raw_scans "
            r"assets\models\shining_scan_high_detail.obj --stride 2 --max-edge 2.2 "
            r"--crop-radius 42 --center-z 386",
            styles["CodeCustom"],
        ),
    ])

    section_break(story, "6. Arquitectura del sistema")
    story.extend([
        body(
            "La solución separa el núcleo geométrico del editor OpenGL. Esta división permite probar "
            "matrices, carga, CSG y persistencia sin abrir una ventana gráfica."
        ),
        data_table(
            ["Módulo", "Responsabilidad", "Dependencias"],
            [
                ("Math.hpp", "Vec3, Mat4, Transform, AABB y rayos", "Biblioteca estándar"),
                ("Mesh", "Vértices, índices, normales, UV y primitivas", "Math"),
                ("ModelIO", "ASC/OBJ/PLY/STL; exportación OBJ/PLY", "Mesh, filesystem"),
                ("Voxel", "Triangulación RGE y CSG volumétrico", "Mesh, Scene"),
                ("Scene", "Objetos, selección, duplicado y materiales", "Mesh"),
                ("SceneIO", "Escena autocontenida y recursos OBJ", "Scene, ModelIO"),
                ("Camera", "Movimiento FPS, orientación y rayo por píxel", "Math"),
                ("Texture", "PPM/BMP y caché de texturas OpenGL", "OpenGL"),
                ("Renderer", "Malla, puntos, gizmo, luces y panel", "OpenGL/FreeGLUT"),
                ("EditorApp", "Eventos, comandos, demo y coordinación", "Todos"),
                ("scan_reconstruct", "Herramienta CLI de reconstrucción", "scan3d_core"),
            ],
            [3.5 * cm, 9.0 * cm, 4.3 * cm],
            repeat=True,
            font_size=7.6,
        ),
        Spacer(1, 0.35 * cm),
        heading("6.1 Modelo de datos", 2),
        body(
            "SceneObject agrupa identificador, nombre, Mesh compartida, Transform, Material, modo de "
            "render, ruta de textura y visibilidad. El modelo de escena evita duplicar geometría al "
            "clonar un objeto; la serialización, en cambio, exporta recursos independientes para que "
            "el archivo guardado no dependa de memoria ni rutas originales."
        ),
        heading("6.2 Bibliotecas externas", 2),
        bullet("OpenGL y GLU: rasterización, iluminación de compatibilidad, texturas y perspectiva."),
        bullet("FreeGLUT: ventana, contexto y eventos de teclado/mouse."),
        bullet("CMake/Ninja: configuración y compilación reproducible."),
        body(
            "La lectura de modelos, matemáticas, reconstrucción, selección, CSG y formato de escena "
            "son implementación propia. Esto documenta y justifica el uso externo según la restricción."
        ),
    ])

    section_break(story, "7. Desarrollo del editor")
    story.extend([
        heading("7.1 Escena y selección", 2),
        body(
            "La escena mantiene un vector de objetos y un índice seleccionado. El clic genera un rayo "
            "en coordenadas de vista y evalúa las AABB transformadas; se elige la intersección positiva "
            "más cercana. Tab permite selección secuencial. Las primitivas, cargas y resultados CSG "
            "entran por el mismo método addMesh."
        ),
        heading("7.2 Transformaciones y gizmo", 2),
        body(
            "G, R y S seleccionan traslación, rotación o escala; X, Y y Z seleccionan el eje; + y – "
            "aplican el incremento. El renderer multiplica la matriz de modelo y dibuja un gizmo RGB "
            "sobre el objeto seleccionado, además de una caja amarilla de resaltado."
        ),
        heading("7.3 Cámara y proyección", 2),
        body(
            "W/A/S/D/Q/E desplazan la cámara libre; arrastrar el mouse modifica yaw y pitch; la rueda "
            "avanza o retrocede. gluPerspective configura el frustum según el tamaño de ventana."
        ),
        heading("7.4 Apariencia", 2),
        body(
            "Cada objeto define los cuatro parámetros solicitados: color ambiente, difuso, especular "
            "y shininess. C cambia entre seis materiales, N activa la textura y L alterna iluminación. "
            "M recorre sólido, wireframe y puntos. El panel muestra vértices, caras y formato."
        ),
        heading("7.5 Operaciones booleanas", 2),
        body(
            "F5, F6 y F7 operan el objeto seleccionado con el siguiente objeto de la escena. La "
            "resolución se limita a 52 celdas sobre el eje mayor para mantener tiempos interactivos. "
            "El resultado vuelve como un SceneObject editable."
        ),
        heading("7.6 Persistencia y escena demostrativa", 2),
        body(
            "F2 guarda y F3 carga scenes/escena_demo.scene3d. El archivo registra cámara, iluminación, "
            "animación, selección, transformaciones, materiales, textura, modo y visibilidad. Cada malla "
            "se exporta a una carpeta de recursos OBJ asociada. La escena inicial carga el escaneo, un "
            "cubo y una esfera para demostrar edición y CSG."
        ),
        heading("7.7 Controles principales", 2),
        data_table(
            ["Acción", "Control", "Acción", "Control"],
            [
                ("Cámara", "WASDQE / mouse", "Cargar modelo", "O"),
                ("Seleccionar", "Clic / Tab", "Agregar", "1 / 2 / 3"),
                ("Transformar", "G/R/S + XYZ +/–", "Duplicar", "V"),
                ("Vista", "M", "Material / textura / luz", "C / N / L"),
                ("Guardar / cargar", "F2 / F3", "Exportar", "F4"),
                ("CSG", "F5 / F6 / F7", "Reconstruir RGE/ASC", "F8"),
                ("Animación", "Espacio", "Menú completo", "Clic derecho"),
            ],
            [4.5 * cm, 3.6 * cm, 5.2 * cm, 3.6 * cm],
            repeat=False,
            font_size=8,
        ),
    ])

    section_break(story, "8. Resultados obtenidos")
    story.extend([
        metric_cards([
            ("4,245,781", "puntos procesados"),
            ("295,239", "vértices finales"),
            ("519,686", "caras finales"),
        ]),
        Spacer(1, 0.35 * cm),
        body(
            "La reconstrucción de alta resolución aplica el registro de cada toma, conserva la "
            "conectividad ordenada del sensor y elimina las placas lejanas de la mesa. La versión "
            "stride 4 reduce la densidad para cargar con rapidez en la escena demostrativa."
        ),
        Image(str(PREVIEW), width=17.0 * cm, height=9.56 * cm),
        p(
            "Figura 1. Vistas isométrica, superior y frontal de la malla de alta resolución.",
            styles["SmallCustom"],
        ),
        heading("8.1 Verificación del software", 2),
        body(
            "La compilación Release produjo Shining3DStudio.exe y scan_reconstruct.exe. CTest ejecutó "
            "pruebas de matrices homogéneas, primitivas, ida y vuelta OBJ/PLY, CSG por intersección y "
            "guardado/carga de escena; todas finalizaron correctamente."
        ),
        data_table(
            ["Prueba", "Resultado", "Evidencia"],
            [
                ("Matriz T·S", "Aprobada", "(1,1,1) → (3,4,5)"),
                ("Cubo", "Aprobada", "8 vértices / 12 caras"),
                ("OBJ y PLY", "Aprobada", "Exportación y recarga"),
                ("CSG", "Aprobada", "Intersección no vacía"),
                ("SceneIO", "Aprobada", "2 objetos restaurados"),
                ("Reconstrucción real", "Aprobada", "37 RGE registrados → OBJ/PLY"),
            ],
            [5.2 * cm, 3.0 * cm, 8.5 * cm],
            repeat=False,
            font_size=8.3,
        ),
        heading("8.2 Limitaciones observadas", 2),
        bullet("Las capturas dejan huecos en zonas ocluidas; reducir el stride aumenta detalle y tamaño, pero no inventa datos ausentes."),
        bullet("El PLY de entrada se limita a ASCII; el programa escribe PLY ASCII compatible."),
        bullet("El CSG es aproximado y su resolución está orientada a demostración interactiva."),
        bullet("La validación visual automatizada de la ventana dependía de aprobación del entorno; se validó compilación, núcleo y renders estáticos."),
    ])

    section_break(story, "9. Conclusiones")
    story.extend([
        bullet(
            "Se completó el flujo de adquisición a edición con los datos reales del escáner: "
            "37 capturas y más de 4.2 millones de puntos."
        ),
        bullet(
            "El reconstructor propio genera dos niveles de malla y exporta OBJ/PLY sin bibliotecas "
            "geométricas externas."
        ),
        bullet(
            "El editor OpenGL cubre escena multiobjeto, selección, cámara, perspectiva, gizmo, "
            "transformaciones homogéneas, apariencia, texturas, modos de render, CSG y persistencia."
        ),
        bullet(
            "La arquitectura desacoplada permitió probar los elementos críticos sin contexto gráfico; "
            "todas las pruebas automatizadas del núcleo fueron aprobadas."
        ),
        bullet(
            "La superficie final usa la topología ordenada real del RGE; el voxel se conserva únicamente "
            "para las operaciones CSG interactivas del editor."
        ),
        Spacer(1, 0.45 * cm),
        metric_cards([
            ("100%", "bloques funcionales trazados"),
            ("2", "mallas de entrega"),
            ("1", "escena demostrativa integrada"),
        ]),
        heading("Trabajo futuro", 2),
        body(
            "Como mejora posterior se propone cierre de huecos mediante superficie implícita, "
            "decimación por error cuadrático, PLY binario, sombreadores GLSL modernos y un panel GUI "
            "con edición numérica de materiales y transformaciones."
        ),
    ])

    section_break(story, "10. Referencias bibliográficas")
    refs = [
        "[1] Maldonado Quispe, P. (2026). <i>Computación Gráfica - Proyecto Final: Sistema de Digitalización y Edición de Modelos 3D</i>. Enunciado del curso.",
        '[2] SHINING 3D. <i>EinScan SE/SP V2 - Technical Specifications</i>. '
        '<link href="https://encdn.shining3d.com/2020/08/-ru-einscan-se_sp-v2-20230329-v0.2.pdf" color="#3D8DFF">Ficha oficial</link>. Consultado el 23-07-2026.',
        '[3] Khronos Group. <i>OpenGL Reference Pages</i>. '
        '<link href="https://registry.khronos.org/OpenGL-Refpages/" color="#3D8DFF">https://registry.khronos.org/OpenGL-Refpages/</link>. Consultado el 23-07-2026.',
        '[4] freeglut project. <i>The FreeGLUT Project</i>. '
        '<link href="https://github.com/freeglut/freeglut" color="#3D8DFF">https://github.com/freeglut/freeglut</link>. Consultado el 23-07-2026.',
        "[5] Foley, J. D., van Dam, A., Feiner, S. K. y Hughes, J. F. (1996). <i>Computer Graphics: Principles and Practice</i>. Addison-Wesley.",
        "[6] Akenine-Möller, T., Haines, E. y Hoffman, N. (2018). <i>Real-Time Rendering</i>, 4.ª ed. CRC Press.",
        "[7] Preparata, F. P. y Shamos, M. I. (1985). <i>Computational Geometry: An Introduction</i>. Springer.",
    ]
    story.extend([p(ref, styles["RefCustom"]) for ref in refs])
    story.extend([
        heading("Fuentes de datos y software", 2),
        body(
            "Las cifras de puntos, vértices, caras, tiempos y tamaños provienen de la "
            "ejecución local del código sobre los archivos ASC/RGE entregados. Las rutas, comandos y "
            "controles corresponden a la versión incluida en esta carpeta."
        ),
    ])

    section_break(story, "Anexo A. Matriz de cumplimiento")
    requirements = [
        ("1", "Investigar la tecnología", "Sección 4 y referencias", "Cumple"),
        ("2", "Digitalizar objetos físicos", "37 capturas ASC/RGE reales", "Cumple"),
        ("3", "Obtener modelo reconstruido", "OBJ/PLY en assets/models", "Cumple"),
        ("4", "Exportar formato estándar", "ModelIO::saveOBJ/savePLY", "Cumple"),
        ("5", "Editor 3D OpenGL", "Shining3DStudio.exe", "Cumple"),
        ("6", "Múltiples objetos", "Scene::objects", "Cumple"),
        ("7", "Cargar varios modelos", "ASC/OBJ/PLY/STL", "Cumple"),
        ("8", "Selección de objetos", "Rayo-AABB y Tab", "Cumple"),
        ("9", "Agregar/eliminar", "1/2/3 y Supr", "Cumple"),
        ("10", "Duplicar", "V", "Cumple"),
        ("11", "Cámara libre", "WASDQE + mouse", "Cumple"),
        ("12", "Perspectiva", "gluPerspective", "Cumple"),
        ("13", "Gizmo de ejes", "XYZ global y local", "Cumple"),
        ("14", "TRS", "G/R/S + XYZ +/–", "Cumple"),
        ("15", "Matrices homogéneas", "Mat4 y Transform", "Cumple"),
        ("16", "Iluminación A/D/E", "Light0 + modelo global", "Cumple"),
        ("17", "Materiales y brillo", "Material por objeto", "Cumple"),
        ("18", "Texturas", "PPM/BMP + UV", "Cumple"),
        ("19", "Sólido/wireframe", "M, también puntos", "Cumple"),
        ("20", "Información de modelo", "Panel HUD", "Cumple"),
        ("21", "Booleanas", "F5/F6/F7", "Cumple"),
        ("22", "Guardar escena", "F2", "Cumple"),
        ("23", "Cargar escena", "F3", "Cumple"),
        ("24", "Escena demostrativa", "Escaneo + cubo + esfera", "Cumple"),
    ]
    story.append(data_table(
        ["N.º", "Requisito", "Evidencia", "Estado"],
        requirements,
        [1.2 * cm, 7.0 * cm, 7.0 * cm, 2.0 * cm],
        repeat=True,
        font_size=7.8,
    ))

    section_break(story, "Anexo B. Compilación y demostración")
    story.extend([
        heading("B.1 Compilar", 2),
        p(r".\build_msys2.ps1", styles["CodeCustom"]),
        body(
            "El script configura CMake con Ninja y g++ UCRT64, compila en Release, ejecuta CTest y "
            "copia los ejecutables y libfreeglut.dll a la raíz."
        ),
        heading("B.2 Ejecutar la escena demostrativa", 2),
        p(r".\run_demo.ps1", styles["CodeCustom"]),
        heading("B.3 Reconstruir manualmente", 2),
        p(
            r".\scan_reconstruct.exe assets\raw_scans "
            r"assets\models\shining_scan_high_detail.obj --stride 2 --max-edge 2.2 "
            r"--crop-radius 42 --center-z 386",
            styles["CodeCustom"],
        ),
        heading("B.4 Secuencia sugerida de exposición", 2),
        bullet("Mostrar el escaneo y alternar sólido/wireframe/puntos con M."),
        bullet("Seleccionar por clic; aplicar G/R/S sobre X/Y/Z."),
        bullet("Duplicar, agregar primitivas y modificar material/textura/luz."),
        bullet("Ejecutar unión, intersección y diferencia con F5/F6/F7."),
        bullet("Guardar con F2, cerrar/cambiar y restaurar con F3."),
        bullet("Explicar la reconstrucción con F8 o mediante la herramienta CLI."),
    ])

    section_break(story, "Anexo C. Estructura de la entrega")
    story.extend([
        p(
            "CMakeLists.txt<br/>"
            "README.md<br/>"
            "include/scan3d/ &nbsp;&nbsp; interfaces C++<br/>"
            "src/ &nbsp;&nbsp; implementación del núcleo y editor<br/>"
            "tools/scan_reconstruct.cpp &nbsp;&nbsp; reconstructor CLI<br/>"
            "assets/raw_scans/ &nbsp;&nbsp; 37 capturas ASC y RGE<br/>"
            "assets/registration/ &nbsp;&nbsp; matrices compactas de registro<br/>"
            "assets/models/ &nbsp;&nbsp; mallas OBJ y PLY<br/>"
            "assets/textures/ &nbsp;&nbsp; textura de demostración<br/>"
            "tests/core_tests.cpp &nbsp;&nbsp; pruebas automatizadas<br/>"
            "docs/ &nbsp;&nbsp; informe, presentación e imágenes",
            styles["CodeCustom"],
        ),
        body(
            "La carpeta contiene el código fuente completo, los modelos tridimensionales generados, "
            "el informe técnico y la presentación final solicitados por el enunciado."
        ),
    ])
    return story


def main():
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    doc = SimpleDocTemplate(
        str(OUTPUT),
        pagesize=A4,
        rightMargin=1.7 * cm,
        leftMargin=1.7 * cm,
        topMargin=1.65 * cm,
        bottomMargin=1.45 * cm,
        title="Informe Técnico - Shining 3D Studio",
        author="Proyecto de Computación Gráfica",
        subject="Digitalización, reconstrucción y edición de modelos 3D",
    )
    doc.build(build_story(), onFirstPage=header_footer, onLaterPages=header_footer)
    print(OUTPUT)


if __name__ == "__main__":
    main()
