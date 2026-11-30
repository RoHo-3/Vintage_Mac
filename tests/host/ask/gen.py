# The command table (src/commands.c) as X(name, keys, help) lines for ask/t.c,
# made fresh each run so the test always asks the app's real commands.
import re, sys
src, out = sys.argv[1], sys.argv[2]
s = open(src, encoding='latin-1').read()
q = r'("(?:[^"\\]|\\.)*")'
rows = re.findall(r'\{ c[A-Za-z0-9]*, *"[A-Za-z]*", *' + q + r', *' + q + r', *"(?:[^"\\]|\\.)*", *' + q + r' \}', s)
open(out, 'w', encoding='latin-1').write(''.join('X(%s, %s, %s)\n' % r for r in rows))
