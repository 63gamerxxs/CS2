# One-off: turn the gun profiles of the former C# Models.cs into C++ (output committed as src/guns.inc).
import re, sys
s = open(sys.argv[1]).read()
s = s[s.index('        switch (w.Model)'):s.index('    static MeshInstance3D Arm(')]
s = s[s.index('{')+1:s.rindex('        }\n    }')]
s = s.replace('case "p9":\n            case "magnum":', 'case "p9|magnum":').replace('default: // grenades', 'case "":')
parts = re.split(r'\n            case "([^"]*)":', s)
out = []
for name, body in zip(parts[1::2], parts[2::2]):
    if not name: continue
    body = body.strip()
    if body.startswith('{') and body.endswith('}'): body = body[1:-1]
    cond = ' || '.join(f'm == "{n}"' for n in name.split('|'))
    body = re.sub(r'return new\(body, mag, bolt, (.*?), (new\(.*?\)|twoHand), new\((.*?)\)\);', lambda g: f'return {{{g[1]}, {g[2].replace("new(", "V2{").replace(")", "}")}, V2{{{g[3]}}}}};', body)
    body = (body.replace('foreach (var s in new[] { -1f, 1f })', 'for (float s : {-1.f, 1.f})')
                .replace('new Vector3(', 'V3(').replace('MathF.PI', 'PI').replace('w.Silenced', 'w.silenced').replace('w.Model', 'm'))
    body = re.sub(r'new Vector2\((.*?)\)', r'V2{\1}', body)
    body = re.sub(r'\bvar (\w+) = ', r'std::string \1 = ', body).replace('std::string twoHand', 'V2 twoHand')
    out.append(f'if ({cond}) {{\n{body}\n}}')
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
