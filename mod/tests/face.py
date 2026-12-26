# SPDX-License-Identifier: GPL-3.0-only
"""The pedal face in headless Chromium with mod-ui's own widget code and a clock
that only moves when told to. Needs playwright and mod-ui (cloned to $PB_CACHE)."""
import json, os, re, sys, tempfile
from contextlib import contextmanager

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../tools'))
import face_click_test as fct

BUNDLE = os.path.join(HERE, '../bundle/fart-tracker.lv2')


class Face:
    def __init__(self, page):
        self.page = page

    def change(self, symbol, value):
        self.page.evaluate('([s, v]) => fire({type: "change", symbol: s, value: v})', [symbol, value])

    def wait(self, ms):
        self.page.clock.run_for(ms)

    def screen(self):
        """RGB rows of the 240 x 240 canvas."""
        import numpy as np
        d = self.page.evaluate('Array.from(document.querySelector(".fmo-screen").getContext("2d").getImageData(0,0,240,240).data)')
        return np.array(d, np.uint8).reshape(240, 240, 4)[:, :, :3]

    def sets(self):
        """Values the face has sent to the plugin since the last call."""
        return self.page.evaluate('log.splice(0)')


@contextmanager
def open_face():
    from playwright.sync_api import sync_playwright
    b = fct.load_bundle(BUNDLE)
    css = open(b['css']).read().replace('{{{cns}}}', '').replace('{{{ns}}}', '')
    css = re.sub(r'url\(/resources/([^)]+)\)', lambda m: 'url(file://%s/%s)' % (os.path.abspath(b['res']), m.group(1)), css)
    html = re.sub(r'\{\{#.*?\}\}.*?\{\{/.*?\}\}', '', open(b['html']).read(), flags=re.S).replace('{{{cns}}}', '')
    html = html.replace('fmo-power"', 'fmo-power on"')
    page = fct.PAGE % dict(modui=fct.mod_ui_path(None), css=css, html=html, ports=json.dumps(b['ports']),
                           script=json.dumps(open(b['js']).read()))
    with tempfile.TemporaryDirectory() as tmp, sync_playwright() as pw:
        path = os.path.join(tmp, 'face.html')
        open(path, 'w').write(page)
        browser = pw.chromium.launch(args=['--allow-file-access-from-files'])
        pg = browser.new_page(viewport={'width': 800, 'height': 760}, device_scale_factor=1)
        pg.clock.install(time=1000)
        pg.goto('file://' + path)
        pg.clock.pause_at(3000)
        assert pg.evaluate('window.ready') and not pg.evaluate('errors.length'), pg.evaluate('errors')
        yield Face(pg)
        errors = pg.evaluate('errors')
        browser.close()
        assert not errors, errors
