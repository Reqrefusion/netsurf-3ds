'''Static source evidence only. Does not load, compile or run the browser.

Pass the folder containing browser-compat-data.tgz, css.tgz and idl.tgz
(npm packages @mdn/browser-compat-data, @webref/css and @webref/idl).
Only JSON and WebIDL are read. No archive paths are extracted.
'''
import argparse
import csv
import json
import re
import tarfile
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JS = ROOT / 'netsurf/content/handlers/javascript/duktape'
HTML = ROOT / 'netsurf/content/handlers/html'


def source(path):
    return path.read_text(encoding='utf-8', errors='replace')


def collect(folder):
    features = defaultdict(set)
    versions = {}
    for name in ('browser-compat-data', 'css', 'idl'):
        with tarfile.open(folder / (name + '.tgz')) as tar:
            meta = json.load(tar.extractfile('package/package.json'))
            versions[name] = meta['version']
            if name == 'browser-compat-data':
                data = json.load(tar.extractfile('package/data.json'))

                def walk(obj, path):
                    if '__compat' in obj:
                        features[path].add('BCD')
                    for key, val in obj.items():
                        if not key.startswith('__') and isinstance(val, dict):
                            walk(val, path + '.' + key)

                for section in ('html', 'css', 'javascript', 'api'):
                    walk(data[section], section)
            elif name == 'css':
                data = json.load(tar.extractfile('package/css.json'))
                for spec, section in [('properties', 'properties'), ('atrules', 'at-rules'),
                                      ('selectors', 'selectors'), ('functions', 'functions')]:
                    for item in data[spec]:
                        key = item['name'].lstrip('@:').removesuffix('()')
                        features['css.' + section + '.' + key].add('WebRef')
            else:
                for member in tar:
                    if not member.name.endswith('.idl'):
                        continue
                    text = tar.extractfile(member).read().decode()
                    text = re.sub(r'//[^\n]*|/\*.*?\*/', '', text, flags=re.S)
                    for interface, body in re.findall(
                            r'\b(?:interface|namespace)\s+(?!mixin\b)(\w+)[^{;]*\{([^}]*)}', text):
                        features['api.' + interface].add('IDL')
                        for declaration in body.split(';'):
                            decl = re.sub(r'\[[^]]*\]', '', declaration).strip()
                            match = re.search(r'\bconst\s+\S+\s+(\w+)\s*=', decl)
                            if not match:
                                match = re.search(r'\b([A-Za-z_]\w*)\s*(?:\([^()]*\))?$', decl)
                            if (match and match[1] not in ('stringifier', 'iterable', 'maplike', 'setlike')
                                    and not decl.startswith(('iterable<', 'readonly maplike<', 'readonly setlike<'))):
                                features['api.' + interface + '.' + match[1]].add('IDL')
    return features, versions


def evidence(features):
    found = defaultdict(set)
    for p in JS.glob('*.bnd'):
        for cls, key, impl in re.findall(
                r'(?m)^(?:getter|setter|method)\s+(\w+)::(\w+)\s*\([^)]*\)\s*(%\{|;)', source(p)):
            found['api.' + cls].add('binding-file')
            found['api.' + cls + '.' + key].add('binding-body' if impl == '%{' else 'binding-declaration')
    for tag in re.findall(r'HTML_ELEMENT_STRINGS_ENTRY\(([A-Z0-9]+)\)',
                          source(ROOT / 'libdom/include/dom/html/html_elements.h')):
        found['html.elements.' + tag.lower()].add('tag-enum')
    for path in HTML.glob('*.c'):
        text = source(path)
        for tag in re.findall(r'DOM_HTML_ELEMENT_TYPE_([A-Z0-9]+)', text):
            found['html.elements.' + tag.lower()].add('html-reference')
        for key in re.findall(r'css_computed_(\w+)\s*\(', text):
            found['css.properties.' + key.replace('_', '-')].add('computed-read')
    for prop in re.findall(r'CSS_PROP_(\w+)\s*(?:=|,)', source(ROOT / 'libcss/include/libcss/properties.h')):
        found['css.properties.' + prop.lower().replace('_', '-')].add('property-enum')
    for prop in re.findall(r'css__parse_(\w+)\s*(?:,|\n\})', source(ROOT / 'libcss/src/parse/properties/properties.c')):
        found['css.properties.' + prop.replace('_', '-')].add('parser-entry')
    for path in [JS / 'polyfill.js', JS / 'web-platform.js']:
        text = source(path)
        for obj, key in re.findall(r"provide\((?:g\.)?(\w+)(?:\.prototype)?, '(\w+)'", text):
            if obj == 'g':
                found['api.' + key].add('js-helper')
            else:
                found['javascript.builtins.' + obj + '.' + key].add('js-helper')
        for obj, key in re.findall(r'(?:g\.)?([A-Z]\w+)(?:\.prototype)?\.(\w+)\s*=\s*function', text):
            section = 'api.' if obj == 'XMLHttpRequest' else 'javascript.builtins.'
            found[section + obj + '.' + key].add('js-helper')
        for key in re.findall(r"(?:method\(|define\(element, )'(\w+)'", text):
            found['api.Element.' + key].add('js-helper')
        for key in re.findall(r"reflect\('(\w+)'", text):
            found['api.HTMLElement.' + key].add('attribute-reflection')
    for name in re.findall(r'^\s*\{ "([a-z-]+)", \{ css__parse_', source(ROOT / 'libcss/src/parse/language.c'), re.M):
        found['css.properties.' + name].add('alias')
    for name in re.findall(r'TOKEN_PROPERTY\((\w+), CSS_PROP_', source(ROOT / 'libcss/src/select/properties/modern.c')):
        found['css.properties.' + name.replace('_', '-')].add('token-cascade')
    for p in [*HTML.glob('*.c'), ROOT / 'netsurf/frontends/framebuffer/gui.c']:
        for name in re.findall(r'css_computed_tokens\([^,]+,\s*CSS_PROP_(\w+)\)', source(p)):
            found['css.properties.' + name.lower().replace('_', '-')].add('token-read')
    helpers = source(JS / 'web-platform.js')
    for name in ['IntersectionObserver','ResizeObserver','AbortSignal','AbortController']:
        if 'function ' + name + '(' in helpers:
            found['api.' + name].add('js-helper')
            for key in re.findall(r'\b' + name + r'\.(?:prototype\.)?(\w+)\s*=', helpers):
                found['api.' + name + '.' + key].add('js-helper')
    for name in ['requestIdleCallback', 'cancelIdleCallback']:
        if 'g.' + name + ' =' in helpers:
            found['api.Window.' + name].add('js-helper')
    for key in ('border-top-left-radius', 'border-top-right-radius',
                'border-bottom-right-radius', 'border-bottom-left-radius'):
        if 'CSS_PROP_BORDER_TOP_LEFT_RADIUS + i' in source(HTML / 'redraw.c'):
            found['css.properties.' + key].add('token-read')
    for name, file in [('javascript.builtins.Promise', 'es6-promise'),
                       ('api.URLSearchParams', 'url-search-params-polyfill')]:
        if (JS / 'vendor' / (file + '.js')).exists():
            found[name].add('vendor-source')
    # Match builtin names as weak evidence, not implementation guarantees.
    symbols = set(re.findall(r'\bduk_bi_(\w+)\(', source(JS / 'duktape.c')))
    normalize = lambda s: s.lower().replace('_', '')
    symbols = {normalize(s.removesuffix('_shared')) for s in symbols}
    for path in features:
        parts = path.split('.')
        if parts[:2] == ['javascript', 'builtins'] and len(parts) == 4:
            owner, member = map(normalize, parts[2:])
            if owner + member in symbols or owner + 'prototype' + member in symbols:
                found[path].add('duktape-symbol')
    helpers = source(JS / 'polyfill.js') + source(JS / 'web-platform.js')
    for interface, names in {
        'Document': 'querySelector querySelectorAll getElementsByClassName images forms',
        'Element': 'querySelector querySelectorAll getElementsByClassName',
        'HTMLElement': 'dataset',
        'TextEncoder': 'encode encodeInto encoding',
        'TextDecoder': 'decode encoding ignoreBOM fatal',
        'CSSStyleDeclaration': 'getPropertyValue getPropertyPriority setProperty removeProperty item length cssText',
    }.items():
        for name in names.split():
            if name in helpers:
                found['api.' + interface + '.' + name].add('js-reference')
    if 'window.screen = {' in source(JS / 'polyfill.js'):
        for name in ('width', 'height', 'availWidth', 'availHeight', 'availLeft', 'availTop', 'colorDepth', 'pixelDepth'):
            found['api.Screen.' + name].add('fixed-screen')
    for key in re.findall(r"installCollection\('(\w+)'", helpers):
        found['api.Document.' + key].add('js-reference')
    for key in re.findall(r'perf\.(\w+)\s*=', helpers):
        found['api.Performance.' + key].add('js-helper')
    for key in re.findall(r'Port\.prototype\.(\w+)\s*=', helpers):
        found['api.MessagePort.' + key].add('js-helper')
    if 'function MessageChannel()' in helpers:
        found['api.MessageChannel'].add('js-helper')
    if 'g.structuredClone = clone' in helpers:
        found['api.Window.structuredClone'].add('js-helper')
    for scope, iface in [('proto', 'Element'), ('doc', 'Document')]:
        for key in re.findall(r"expose\(" + scope + r",\s*'(\w+)'", helpers):
            found['api.' + iface + '.' + key].add('js-helper')
    for key in re.findall(r'Animation\.prototype\.(\w+)\s*=', helpers):
        found['api.Animation.' + key].add('js-helper')
    if 'function URL(value,base)' in helpers:
        found['api.URL'].add('js-helper')
        for key in 'href protocol host hostname port username password pathname search hash origin searchParams toString toJSON parse canParse'.split():
            found['api.URL.' + key].add('js-reference')
    for key in re.findall(r'\{ CSS_PROP_(FILL|STROKE|STROKE_WIDTH),', source(HTML / 'box_special.c')):
        found['css.properties.' + key.lower().replace('_', '-')].add('svg-paint')
    storage = source(JS / 'storage.js')
    for interface, fields in {
        'IDBFactory':'open deleteDatabase cmp databases',
        'IDBDatabase':'name version objectStoreNames close createObjectStore deleteObjectStore transaction',
        'IDBTransaction':'abort objectStore mode error db',
        'IDBKeyRange':'only bound lowerBound upperBound includes',
        'IDBObjectStore':'put add get getKey getAll getAllKeys count delete clear index createIndex deleteIndex openCursor openKeyCursor',
        'IDBIndex':'get getKey getAll getAllKeys count openCursor openKeyCursor',
        'IDBCursor':'advance continue update delete',
        'Storage':'key length getItem setItem removeItem clear',
        'Window':'localStorage sessionStorage indexedDB'
    }.items():
        for field in fields.split():
            if re.search(r'\b'+field+r'\b', storage):
                found['api.'+interface+'.'+field].add('partial-storage')
    if "prop(g,'visualViewport'" in helpers:
        found['api.Window.visualViewport'].add('partial-viewport')
        for key in 'width height pageLeft pageTop offsetLeft offsetTop scale'.split():
            if key in helpers:
                found['api.VisualViewport.'+key].add('partial-viewport')
    for key in ('scroll','scrollBy','scrollTo'):
        if "prop(g,'"+key+"'" in helpers:
            found['api.Window.'+key].add('partial-scroll')
    if 'dukky_heap_usage' in source(JS / 'dukky.c') and "perf, 'memory'" in helpers:
        found['api.Performance.memory'].add('heap-counters')
    if 'e.deliveryType' in helpers:
        found['api.PerformanceResourceTiming.deliveryType'].add('direct-get-only')
    if 'svg_dashes(' in source(HTML.parent / 'image/svg.c'):
        for name in ('stroke-dasharray', 'stroke-dashoffset'):
            found['css.properties.' + name].add('svg-attributes-inline-only')
    if 'pick_srcset_candidate'  in source(HTML / 'box_special.c'):
        found['html.elements.img.srcset'].add('html-reference')
    if 'rewrite_mask_images' in source(HTML.parent / 'css/cssvar.c'):
        for key in re.findall(r'\{ "(mask(?:-[a-z]+)?)", "background', source(HTML.parent / 'css/cssvar.c')):
            found['css.properties.' + key].add('fallback-rewrite')
    if 'expand_vars_rec' in source(HTML.parent / 'css/cssvar.c'):
        found['css.properties.custom-property'].add('root-vars-only')
    for iface, filename in [('javascript.builtins.Promise', 'es6-promise'),
                            ('api.URLSearchParams', 'url-search-params-polyfill')]:
        vendor = source(JS / 'vendor' / (filename + '.js'))
        for path in features:
            if path.startswith(iface + '.') and path.count('.') == iface.count('.') + 1:
                if re.search(r'\b' + re.escape(path.split('.')[-1]) + r'\b', vendor):
                    found[path].add('vendor-reference')
    for name in re.findall(r"reflect\('\w+', '(\w+)'\)", source(JS / 'web-platform.js')):
        found['html.global_attributes.' + name].add('attribute-reflection')
    if 'window_request_text' in source(JS / 'Window.bnd') and 'g.fetch = function' in helpers:
        for path in ('api.fetch', 'api.XMLHttpRequest', 'api.XMLHttpRequest.send'):
            found[path].add('partial-same-origin-get')
    if 'overrideMimeType = function () {}' in helpers:
        found['api.XMLHttpRequest.overrideMimeType'].add('known-stub')
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archives', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--html', type=Path, help='Optional standalone report')
    args = parser.parse_args()
    features, versions = collect(args.archives)
    found = evidence(features)
    totals = Counter()
    usage = {}
    usage_path = ROOT / 'tools/web_usage.csv'
    if usage_path.exists():
        with usage_path.open(encoding='utf-8') as metrics:
            usage = {r['feature']: r for r in csv.DictReader(metrics)}
    with args.output.open('w', newline='', encoding='utf-8') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['feature', 'reference', 'source_evidence', 'chrome_percent', 'date'])
        order = lambda path: (-float(usage.get(path, {}).get('percent', -1)), path)
        for path in sorted(features, key=order):
            marks = found.get(path, set())
            totals[(path.split('.')[0], bool(marks))] += 1
            writer.writerow([path, '|'.join(sorted(features[path])), '|'.join(sorted(marks)) or 'unresolved',
                             usage.get(path, {}).get('percent', ''), usage.get(path, {}).get('date', '')])
    if args.html:
        template = Path(__file__).with_name('web_inventory.template.html').read_text(encoding='utf8')
        with args.output.open(encoding='utf8') as stream:
            records = [[r['feature'], r['source_evidence'], r['chrome_percent']]
                       for r in csv.DictReader(stream)]
        data = json.dumps(records, separators=(',', ':')).replace('<', '\\u003c')
        args.html.write_text(template.replace('__DATA__', data), encoding='utf8')
    print(versions, len(features), totals)


if __name__ == '__main__':
    main()
