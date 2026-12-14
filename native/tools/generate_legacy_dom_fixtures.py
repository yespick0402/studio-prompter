#!/usr/bin/env python3
"""Run pinned legacy writer functions against real Chromium DOM, synthetic data only."""
import html.parser
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

src = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")
out = pathlib.Path(sys.argv[2])
def extract(pattern):
    match = re.search(pattern, src, re.M | re.S)
    if not match:
        raise RuntimeError("pinned legacy source changed: " + pattern)
    return match.group(0)
def function(name):
    return extract(r"^function " + re.escape(name) + r"\([^\n]*\) \{\n.*?^\}")
parts = [extract(r"^const COMPACT_META_HEADER = [^\n]+;"),
         extract(r"^const defaultConfig = \{\n.*?^\};")]
parts += [function(name) for name in ("normalizeEditorDOMStructure","extractCleanPlainTextFromDOM",
                                     "hasMeaningfulPartialFormatting","makeProjectText","applyPropertyToLockedSpan")]
harness = r"""
const config = structuredClone(defaultConfig);
const editor = document.getElementById('scriptEditor');
const output = [];
function save(name) { output.push({name, txt:makeProjectText()}); }
function span(parent, text) {
  const el=document.createElement('span');
  el.className='partial-token active-selection-lock';
  el.textContent=text;
  parent.appendChild(el);return el;
}
editor.textContent='\n한글 English <>& 😀\u200b\r\n\n끝 \t\n';
save('plain');
editor.replaceChildren();
const outer=span(editor,'가');
applyPropertyToLockedSpan(outer,'color','#ff0000');
applyPropertyToLockedSpan(outer,'fontWeight','400');
applyPropertyToLockedSpan(outer,'fontSize','100px');
const inner=span(outer,'😀');
applyPropertyToLockedSpan(inner,'letterSpacing','8px');
applyPropertyToLockedSpan(inner,'backgroundColor','#ffff00');
outer.append('나');
editor.append('다',document.createElement('br'),'끝');
save('nested');
editor.replaceChildren();
const div=document.createElement('div');
div.textContent='첫';
applyPropertyToLockedSpan(div,'lineHeight','2');
applyPropertyToLockedSpan(div,'textAlign','right');
editor.append(div);
const empty=document.createElement('div');
applyPropertyToLockedSpan(empty,'lineHeight','3');
empty.append(document.createElement('br'));editor.append(empty);
const p=document.createElement('p');
p.textContent='둘';p.style.textAlign='left';editor.append(p);
save('paragraph');
editor.replaceChildren();
const ent=span(editor,'<>&" \u00a0😀');
applyPropertyToLockedSpan(ent,'color','#0000ff');
save('entity');
editor.replaceChildren();
const mixed=span(editor,'A');
applyPropertyToLockedSpan(mixed,'lineHeight','2');
applyPropertyToLockedSpan(mixed,'textAlign','right');
applyPropertyToLockedSpan(mixed,'color','#ff0000');editor.append('B');
save('mixed');
document.getElementById('result').textContent=JSON.stringify(output);
"""
class Capture(html.parser.HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.inside=False
        self.data=[]
    def handle_starttag(self, tag, attrs):
        if tag=="pre" and ("id","result") in attrs:
            self.inside=True
    def handle_endtag(self,tag):
        if tag=="pre":
            self.inside=False
    def handle_data(self,data):
        if self.inside:self.data.append(data)

browser=shutil.which("google-chrome") or shutil.which("chromium") or shutil.which("chromium-browser")
if not browser:raise RuntimeError("Chromium browser unavailable; real DOM gate cannot be skipped")
print(subprocess.check_output([browser,"--version"],text=True).strip(),flush=True)
with tempfile.TemporaryDirectory() as temp:
    root=pathlib.Path(temp)
    page=root/"fixture.html"
    page.write_text('<!doctype html><meta charset="utf-8"><div id="scriptEditor" contenteditable="true"></div><pre id="result"></pre><script>\n'+"\n".join(parts)+"\n"+harness+"\n</script>",encoding="utf-8")
    result=subprocess.run([browser,"--headless","--no-sandbox","--disable-dev-shm-usage","--disable-gpu","--disable-background-networking","--no-first-run","--no-default-browser-check",f"--user-data-dir={root/'profile'}","--dump-dom",page.as_uri()],capture_output=True,timeout=90,check=True)
    cap=Capture();cap.feed(result.stdout.decode("utf-8",errors="strict"))
    if not cap.data:raise RuntimeError("legacy writer DOM produced no fixtures: "+result.stderr.decode(errors="replace")[-4000:])
    fixtures=json.loads("".join(cap.data))
    assert [x["name"] for x in fixtures]==["plain","nested","paragraph","entity","mixed"]
    assert all("\n\n--- [프롬프터 설정값] ---\n" in x["txt"] for x in fixtures)
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(fixtures,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print(f"LEGACY_DOM_GENERATED fixtures={len(fixtures)}")
