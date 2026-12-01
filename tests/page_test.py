from pathlib import Path
from playwright.sync_api import sync_playwright
import tempfile
root=Path(__file__).resolve().parents[1]
html=(root/'release/index.html').read_text()
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path='/usr/bin/chromium',args=['--no-sandbox'])
    page=browser.new_page(viewport={'width':1440,'height':1000},color_scheme='dark',accept_downloads=True)
    errors=[]; requests=[];page.on('pageerror',lambda e:errors.append(str(e)));page.on('request',lambda r:requests.append(r.url))
    page.set_content(html);page.wait_for_timeout(100)
    original=page.evaluate('serialize(current)'); code=page.locator('#presetText').input_value();print('Default config:',len(original.encode()),'bytes ->',len(code),'characters;',len(original.splitlines()),'lines -> 1 line');print('Example:',code)
    assert page.evaluate('(c)=>serialize(decodeConfig(c))',code)==original
    assert page.locator('#shape option').count()==12
    assert page.locator('#copyPreset').inner_text()=='Copy config'
    assert page.locator('#pasteConfig').is_visible()
    page.screenshot(path='/mnt/data/rreticle_054_dark.png',full_page=True)
    page.locator('#presetText').focus();assert page.evaluate("document.getElementById('presetText').selectionEnd===document.getElementById('presetText').value.length")
    page.locator('#copyPreset').click();page.wait_for_timeout(100)
    # Clipboard permission may be denied for an offline page. Explicitly test manual fallback.
    page.evaluate('showPaste()');page.locator('#pasteText').fill('rr1:bad');page.locator('#applyPaste').click();assert page.locator('#pastePanel').is_visible()
    page.locator('#pasteText').fill(code);page.locator('#applyPaste').click();assert page.locator('#importNotice').is_visible();assert page.evaluate('serialize(current)')==original
    page.locator('#newDesign').click();assert not page.locator('#importNotice').is_visible()
    generated=[]
    for name in page.locator('#shape option').all_text_contents():
        page.select_option('#shape',label=name)
        for variant in [False,True]:
            page.locator('#outline').set_checked(variant);page.locator('#center').set_checked(variant)
            text=page.evaluate('serialize(current)');c=page.evaluate('encodeConfig(current)');assert page.evaluate('(c)=>serialize(decodeConfig(c))',c)==text;generated.append((text,c))
    page.select_option('#shape',label='ASCII [.]');page.select_option('#filter',label='Custom');page.locator('#contrast').fill('125');page.locator('#r').fill('-12');generated.append((page.evaluate('serialize(current)'),page.evaluate('encodeConfig(current)')))
    page.evaluate('showPaste()');page.locator('#pasteText').fill(original);page.locator('#applyPaste').click();assert page.evaluate('serialize(current)')==original
    page.locator('#newDesign').click()
    with page.expect_download() as dl:page.locator('.firsttime').click()
    assert dl.value.path().read_bytes()==(root/'release/rreticle.exe').read_bytes()
    page.locator('#tabSource').click();assert page.locator('#sourceText').input_value()==(root/'native/main.cpp').read_text()
    with page.expect_download() as dl:page.locator('#sourceDownload').click()
    assert dl.value.path().read_bytes()==(root/'release/source.zip').read_bytes()
    assert not errors,errors
    assert not [r for r in requests if r.startswith(('http://','https://'))],requests
    for f in (root/'tests').glob('generated_*'):f.unlink()
    for i,(s,c) in enumerate(generated):
        (root/'tests'/f'generated_{i:02}.rreticle').write_text(s);(root/'tests'/f'generated_{i:02}.code').write_text(c)
    print('Config character range:',min(len(c) for _,c in generated),max(len(c) for _,c in generated))
    light=browser.new_page(viewport={'width':1440,'height':1000},color_scheme='light');light.set_content(html);light.wait_for_timeout(100);light.screenshot(path='/mnt/data/rreticle_054_light.png',full_page=True)
    mobile=browser.new_page(viewport={'width':390,'height':844},color_scheme='dark',is_mobile=True,has_touch=True);mobile.set_content(html);mobile.wait_for_timeout(100);assert mobile.evaluate('document.documentElement.scrollWidth <= innerWidth');mobile.screenshot(path='/mnt/data/rreticle_054_mobile.png',full_page=True)
    browser.close()
print(f'{len(generated)} browser roundtrips; source and EXE downloads verified; no HTTP requests.')
