# Arma los PDF del manual en descarga/. Las fotos salen de fotos_manual (herramientas/fotos_manual.cpp).
#   python docs/manual/armar.py [carpeta con las fotos .png]
# En los textos, una foto con números se escribe {foto NOMBRE ANCHO% 1:x,y 2:x,y}, con las medidas de la foto entera a 1400 de ancho
# (los efectos, a 286). {hoja ID} cierra la página con su número y {pag ID} lo escribe en otro lado.
import pathlib, re, subprocess, sys, tempfile
from PIL import Image

aca = pathlib.Path(__file__).resolve().parent
raiz = aca.parent.parent
chrome = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
VENTANA, PLACA, EFECTO = (1400, 892), (1400, 156), (286, 506.6)
EFECTOS = ["chorus", "phaser", "flanger", "tremolo", "drive", "eq", "filter", "delay", "reverb", "crush", "compressor-0", "compressor-1", "compressor-2", "compressor-3"]
# Nombre: de qué foto sale, sus medidas, qué parte se ve (izquierda, arriba, derecha, abajo) y a cuántos puntos de ancho queda
FOTOS = {
    "main": ("main", VENTANA, None, 1400), "split": ("split", VENTANA, (34, 106, 1366, 884), 1300), "performances": ("performances", VENTANA, (34, 106, 1366, 745), 1300),
    "guardar": ("guardar", VENTANA, (34, 106, 1366, 590), 1100), "biblioteca": ("biblioteca", VENTANA, (34, 106, 1366, 745), 1300),
    "arrastrar": ("arrastrar", VENTANA, (34, 106, 1366, 745), 1300), "forma": ("forma", VENTANA, (34, 106, 1366, 586), 1300), "envolvente": ("envolvente", VENTANA, (34, 106, 1366, 586), 1200),
    "matrix": ("matrix", VENTANA, (34, 106, 1366, 725), 1300), "efectos": ("efectos-nightrunner", VENTANA, (34, 106, 1366, 725), 1400), "edit": ("edit-grande", VENTANA, (34, 106, 1366, 726), 1400),
    "fuentes": ("placa-lfo", PLACA, (0, 0, 748, 156), 1300), "lfo": ("placa-lfo", PLACA, (752, 0, 1400, 156), 1200), "env": ("placa-env", PLACA, (752, 0, 1400, 156), 1000), "rnd": ("placa-rnd", PLACA, (752, 0, 1400, 156), 1000),
    "edit-carta": ("edit-grande", VENTANA, (266, 173, 482, 272), 500), "edit-env": ("edit-grande", VENTANA, (50, 276, 576, 497), 900), "edit-frec": ("edit-grande", VENTANA, (581, 276, 813, 497), 480),
    "edit-escala": ("edit-grande", VENTANA, (818, 276, 1174, 497), 700), "edit-salida": ("edit-grande", VENTANA, (1179, 276, 1350, 497), 400), "edit-alg": ("edit-grande", VENTANA, (50, 500, 350, 720), 600),
    "edit-tono": ("edit-grande", VENTANA, (355, 500, 844, 720), 900), "edit-lfo": ("edit-grande", VENTANA, (849, 500, 1350, 720), 900),
    **{e: ("fx-" + e, EFECTO, None, 560) for e in EFECTOS}}

if len(sys.argv) > 1:
    (aca / "fotos").mkdir(exist_ok=True)
    for sale, (entra, (W, H), parte, ancho) in FOTOS.items():
        i = Image.open(pathlib.Path(sys.argv[1]) / (entra + ".png")).convert("RGB")
        if parte:
            w, h = i.size
            i = i.crop((round(parte[0] * w / W), round(parte[1] * h / H), round(parte[2] * w / W), round(parte[3] * h / H)))
        i.thumbnail((ancho, 3000), Image.LANCZOS)
        i.save(aca / "fotos" / (sale + ".jpg"), quality=76, optimize=True)


def foto(m):
    nombre, *resto = m.group(1).split()
    a, b, c, d = FOTOS[nombre][2] or (0, 0, *FOTOS[nombre][1])
    ancho = resto.pop(0) if resto and resto[0].endswith("%") else "100%"
    numeros = ""
    for r in resto:
        n, x, y = re.fullmatch(r"(\d+):([\d.]+),([\d.]+)", r).groups()
        x, y = (float(x) - a) / (c - a), (float(y) - b) / (d - b)
        assert 0 <= x <= 1 and 0 <= y <= 1, m.group(0)
        numeros += f'<span class="n" style="left:{x:.2%};top:{y:.2%}">{n}</span>'
    return f'<figure style="width:{ancho}"><img src="fotos/{nombre}.jpg" alt="">{numeros}</figure>'


for html in sorted(aca.glob("manual.*.html")):
    texto = html.read_text(encoding="utf8")
    paginas = {h: k for k, h in enumerate(re.findall(r"\{hoja (\w+)\}", texto), 2)}
    texto = re.sub(r"\{hoja (\w+)\}", lambda m: f'<div class="pie"><span>GB-1 0.9.0</span><span>{paginas[m.group(1)]}</span></div></section>', texto)
    texto = re.sub(r"\{pag (\w+)\}", lambda m: str(paginas[m.group(1)]), texto)
    texto = re.sub(r"\{foto ([^}]+)\}", foto, texto)
    armado = aca / f"armado.{html.name}"
    armado.write_text(texto, encoding="utf8")
    pdf = raiz / "descarga" / f"GB-1 Manual {html.suffixes[0][1:].upper()}.pdf"
    try:
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as perfil:
            subprocess.run([chrome, "--headless=new", "--disable-gpu", f"--user-data-dir={perfil}", "--no-pdf-header-footer", "--virtual-time-budget=5000",
                            f"--print-to-pdf={pdf}", armado.as_uri()], check=True, timeout=60, capture_output=True)
    finally:
        armado.unlink()
    print(pdf.name, pdf.stat().st_size // 1024, "KB")
