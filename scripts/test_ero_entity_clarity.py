"""Headless tile-shader regression. Requires moderngl, EGL and Pillow. No client files are written."""
from pathlib import Path
from hashlib import sha256
import moderngl as gl
from PIL import Image

root = Path(__file__).resolve().parents[1]
data = root / "data"
ctx = gl.create_standalone_context(backend="egl")
print(ctx.info["GL_RENDERER"])
vert = """#version 330
noperspective out vec3 TexCoord;
void main(){
    vec2 uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(uv * 2.0 - 1.0, 0, 1);
    TexCoord = vec3(uv, 0);
}"""
frag = (data / "shader/tile.frag").read_text()
programs = [ctx.program(vertex_shader=vert, fragment_shader=
            f"#version 330\n#define TW_TILE_TEXTURED\n#define ERO_VARIANT {i}\n" + frag)
            for i in range(3)]
arrays = [ctx.vertex_array(p, []) for p in programs]
target = ctx.simple_framebuffer((39, 39), components=4)
target.use()
neutral = (0, 0, 0, 0)

def render(overlay, settings):
    variant = 2 if settings[3] >= 4 else int(settings != neutral)
    target.clear()
    if overlay:
        programs[variant]["gVertColor"].value = (1, 1, 1, overlay / 100)
        if variant:
            programs[variant]["gClarity"].value = settings
        arrays[variant].render(vertices=3)
    return target.read(components=4)

def check(path):
    before = sha256(path.read_bytes()).digest()
    with Image.open(path) as atlas:
        w, h = atlas.width // 16, atlas.height // 16
        textures = []
        for index in (1, 3, 9, 10, 11, 12, 26, 27):
            x, y = index % 16 * w, index // 16 * h
            pixels = atlas.crop((x, y, x+w, y+h)).convert("RGBA").tobytes()
            tex = ctx.texture_array((w, h, 1), 4, pixels)
            tex.build_mipmaps()
            textures.append(tex)
    for overlay in (0, 50, 100):
        changes = [False] * 5
        for tex in textures:
            tex.use()
            original = render(overlay, neutral)
            for i, settings in enumerate(((.2,0,0,0), (0,-.3,0,0), (0,0,-1,0), (0,0,0,1), (0,0,0,2))):
                result = render(overlay, settings)
                if i < 3:
                    assert original[3::4] == result[3::4]
                changes[i] |= result != original
            assert render(overlay, neutral) == original
        print(path.parent.name, path.name, overlay, changes)
        assert all(changes) if overlay else not any(changes)
    # Simulate the separate decoration draw followed by an unblurred block.
    blurred = False
    for tex in textures:
        tex.use()
        original = render(100, neutral)
        blurred |= render(100, (0, 0, 0, 12)) != original
        assert render(100, neutral) == original
    assert blurred
    for tex in textures:
        tex.release()
    assert sha256(path.read_bytes()).digest() == before

if __name__ == "__main__":
    import sys
    for path in [data / "editor/entities_clear/ddnet.png", data / "assets/entities/comfort/ddnet.png",
                 *map(Path, sys.argv[1:])]:
        check(path)
