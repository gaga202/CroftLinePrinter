#!/usr/bin/env python3
"""render_test schreibt out.pbm – hier als vergrößertes PNG."""
from PIL import Image
im = Image.open('out.pbm').convert('L')
im.resize((im.width * 2, im.height * 2), Image.NEAREST).save('render_test.png')
print('render_test.png', im.size)
