"""Use the main page's canonical appbar in generated standalone pages.

The source is hand-authored index.html, so navigation labels/order never need
maintaining in a second template. Contextual reference actions remain in main.
Only the page shell changes; rendered document bodies are preserved.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
HEADER = re.compile(r'<header class="site-header">.*?</header>', re.S)

def shared_appbar(page, prefix):
    source = (ROOT/'site/index.html').read_text(encoding='utf8')
    headers = HEADER.findall(source)
    if len(headers) != 1: raise ValueError('Expected one canonical appbar')
    header = headers[0].replace('href="#', f'href="{prefix}index.html#').replace('src="assets/', f'src="{prefix}assets/')
    previous = HEADER.search(page)
    if not previous: raise ValueError('Standalone page has no appbar')
    # Keep the file download / back-to-map action without changing the global
    # navigation content or its alignment from one page to the next.
    contextual = re.search(r'<a [^>]*\bdownload[^>]*>.*?</a>', previous[0])
    if not contextual:
        contextual = re.search(r'<a class="text-link"[^>]*>.*?</a>', previous[0])
    page = HEADER.sub(lambda _: header, page, count=1)
    if contextual and 'class="reference-tools"' not in page:
        page = re.sub(r'(<main\b[^>]*>)', lambda m: m[0]+'<p class="reference-tools">'+contextual[0]+'</p>', page, count=1)
    stylesheet = f'<link rel="stylesheet" href="{prefix}accessibility.css">'
    if stylesheet not in page: page = page.replace('</head>', stylesheet+'</head>')
    script = f'<script type="module" src="{prefix}appbar.js"></script>'
    if script not in page: page = page.replace('</body>', script+'</body>')
    return page
