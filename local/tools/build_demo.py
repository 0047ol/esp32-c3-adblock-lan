"""Generate the standalone demo.html preview; never changes firmware artifacts."""
from pathlib import Path
import re
import runpy


def build():
    root=Path(__file__).resolve().parents[1];source=root/'demo'
    html=(source/'index.html').read_text(encoding='utf8')
    # Inject the login preview here, outside the production dashboard sources.
    html=html.replace('</head>', '<script>if(new URLSearchParams(location.search).get("login")==="1")document.documentElement.dataset.loginPreview="locked";</script></head>')
    html=html.replace('</body>',(source/'login-preview.html').read_text(encoding='utf8')+'</body>')
    html=re.sub(r'<link rel=stylesheet href=([\w.-]+)>',lambda match:'<style>\n'+(source/match[1]).read_text(encoding='utf8')+'\n</style>',html)
    html=re.sub(r'<script src=["\']?([\w.-]+)["\']?>\s*</script>',lambda match:'<script>\n'+(source/match[1]).read_text(encoding='utf8')+'\n</script>',html)
    i18n=runpy.run_path(str(root/'tools/build_i18n.py'))
    html=html.replace('/* C3_TRANSLATIONS */{}', i18n['render'](source,[html]).split('const EN=',1)[1].split(';\n  const key=',1)[0])
    assert 'demo-api.js' in (source/'index.html').read_text(encoding='utf8')
    assert not re.search(r'<script src=|<link rel=stylesheet',html)
    target=root/'demo.html';target.write_text(html,encoding='utf8')
    print('Standalone preview generated: demo.html; firmware unchanged')


if __name__=='__main__':build()
