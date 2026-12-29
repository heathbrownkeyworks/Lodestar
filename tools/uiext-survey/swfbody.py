# Writes a SWF's body (decompressed when CWS) for as2dec.py:
#   py -3 tools/uiext-survey/swfbody.py <movie.swf> <out.body>; py -3 tools/uiext-survey/as2dec.py <out.body>
import sys, zlib
d = open(sys.argv[1], 'rb').read()
body = zlib.decompress(d[8:]) if d[:3] == b'CWS' else d[8:]
open(sys.argv[2], 'wb').write(body)

