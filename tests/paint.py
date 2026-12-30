# Draws a picture with the shaders of src/paint.h, as in the car: whole screen and tile, cut to their part, with round corners
import re, sys
from pathlib import Path
from PySide6.QtGui import QGuiApplication, QOffscreenSurface, QOpenGLContext, QVector2D, QVector3D, QVector4D, QImage
from PySide6.QtOpenGL import QOpenGLShader, QOpenGLShaderProgram, QOpenGLFramebufferObject, QOpenGLTexture
import array
base = Path(__file__).resolve().parent.parent
text = (base/'src/paint.h').read_text(); block = text[text.index('const char *src[]={')+19:text.index('for(U i=0;i<2;i++) {\n            U shader')]
block = re.sub(r'(?m)^\s*//.*$', '', block)
parts = [''.join(re.findall(r'"([^"]*)"', p)) for p in re.split(r'(?<="),\s*\n', block)]
parts = [p.encode().decode('unicode_escape') for p in parts]; mediump = 'precision highp float;'
assert len(parts) == 2 and 'attribute vec2 p;' in parts[0] and mediump in parts[1]
parts = [re.sub(r'#ifdef.*?\n(.*?)\n#else.*?#endif', r'\1', p, flags=re.S).replace(mediump, '').replace('highp ', '') for p in parts]      # this computer's OpenGL does not know it
app = QGuiApplication(sys.argv); surface = QOffscreenSurface(); surface.create(); gl = QOpenGLContext(); assert gl.create() and gl.makeCurrent(surface)
f = gl.functions(); program = QOpenGLShaderProgram()
for kind, code in zip((QOpenGLShader.Vertex, QOpenGLShader.Fragment), parts): assert program.addShaderFromSourceCode(kind, code), program.log()
program.bindAttributeLocation('p', 0); assert program.link(), program.log()
W, H, TH = (int(re.search(n+r'=(\d+)', (base/'src/shared.h').read_text()).group(1)) for n in ('Canvas', 'MainHeight', 'TileHeight'))
assert TH/240 >= 2          # else the phone makes everything smaller, on the whole screen too
def draw(w, h, cut, low, radius, lines=False):
    crop = (cut/W, low/H)
    # luma: bright in the part to be shown, dark behind it
    cx, cy = round(crop[0]*W), round(crop[1]*H); y = bytearray(W*H*4)
    for row in range(cy): y[row*W*4:(row*W+cx)*4] = (b'\xc8'*4+b'\x32'*4)*(cx//2) if lines else b'\xc8'*(cx*4)
    box = QOpenGLFramebufferObject(w, h); box.bind(); program.bind(); keep = []
    for i, (data, aw, ah, name) in enumerate(((bytes(y), W, H, 'luma'), (b'\x80'*(W*H), W//2, H//2, 'chroma'))):
        image = QImage(data, aw, ah, aw*4, QImage.Format_RGBA8888)
        t = QOpenGLTexture(image, QOpenGLTexture.DontGenerateMipMaps); t.setMinMagFilters(QOpenGLTexture.Linear, QOpenGLTexture.Linear); t.setWrapMode(QOpenGLTexture.ClampToEdge); t.bind(i); program.setUniformValue1i(name, i); keep.append(t)
    program.setUniformValue('last', QVector4D((cut-.5)/W, (low-.5)/H, (cut-1)/W, (low-1)/H)); program.setUniformValue('crop', QVector2D(*crop)); program.setUniformValue('bend', QVector3D(w/2/radius, h/2/radius, 1/radius) if radius else QVector3D(0, 0, 1/44))
    f.glViewport(0, 0, w, h); corners = array.array('f', [-1, -1, 1, -1, -1, 1, 1, 1]).tobytes()
    from PySide6.QtOpenGL import QOpenGLBuffer
    b = QOpenGLBuffer(); b.create(); b.bind(); b.allocate(corners, len(corners)); program.enableAttributeArray(0); program.setAttributeBuffer(0, 0x1406, 0, 2); f.glDrawArrays(5, 0, 4)
    image = box.toImage(); box.release(); return lambda y, x: image.pixelColor(x, y).red()
for w, h, cut, low, radius in ((748, 856, 748, H, 40), (748, 397, W, TH, 33), (748, 856, W, H, 0)):
    a = draw(w, h, cut, low, radius); far = int(radius*.29)
    assert all(v > 190 for v in (a(h//2, 0), a(h//2, w-1), a(0, w//2), a(h-1, w//2))), (w, h)      # to the very edge, nothing dark shines in
    for y in (0, h-1):
        for x in (0, w-1): assert (a(y, x) < 5) == bool(radius), (w, h, x, y, a(y, x))
    if radius: assert all(a(y, x) > 190 for y in (radius, h-1-radius) for x in (radius, w-1-radius)) and a(far-3, far-3) < 60 and a(far+3, far+3) > 150
# The whole screen point for point: lines one point wide stay as they are, from the left edge to the right one
a = draw(748, 856, 748, H, 40, True)
assert all(abs(a(400, x)-(50 if x & 1 else 200)) <= 2 for x in range(748)), [a(400, x) for x in range(730, 748)]
a = draw(748, 856, 747.5, H, 40, True); print('before: contrast at the right edge', abs(a(400, 740)-a(400, 741)), 'of 150')
print('OK')
