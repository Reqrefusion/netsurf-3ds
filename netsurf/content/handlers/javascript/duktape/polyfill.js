
/*
 * Compatibility shims for the classic, DOM-heavy games on froxot.de.
 * Duktape itself handles their ES5 syntax; these fill the browser API
 * gaps in NetSurf's DOM bindings.
 */
(function () {
    var doc;
    try { doc = document; } catch (e) { return; }
    if (!doc) return;

    function eachElement(root, tag, out) {
        // Start at the root element because the DOCTYPE has no JS wrapper.
        var child = root === doc ? doc.documentElement : (root ? root.firstChild : null);
        tag = tag ? String(tag).toLowerCase() : '';
        while (child) {
            if (child.nodeType === 1) {
                var name = child.nodeName ? String(child.nodeName).toLowerCase() : '';
                if (!tag || tag === '*' || name === tag) out.push(child);
                eachElement(child, tag, out);
            }
            child = child.nextSibling;
        }
        return out;
    }

    function makeCollection(list) {
        list.item = function (i) { return this[i] || null; };
        list.namedItem = function (name) {
            for (var i = 0; i < this.length; i++) {
                var el = this[i];
                if (el.id === name || el.getAttribute('name') === name) return el;
            }
            return null;
        };
        try {
            return new Proxy(list, {
                get: function (target, prop) {
                    if (typeof prop === 'string' && !(prop in target)) {
                        for (var i = 0; i < target.length; i++) {
                            var el = target[i];
                            if (el.id === prop || el.getAttribute('name') === prop) return el;
                        }
                    }
                    return target[prop];
                }
            });
        } catch (e) {
            return list;
        }
    }

    Object.defineProperty(window, '__nsElementChildren', {
        value: function (parent) {
            var result = [];
            for (var child = parent.firstElementChild; child; child = child.nextElementSibling) {
                result.push(child);
            }
            return makeCollection(result);
        }
    });

    function declarations(el) {
        var text = el.getAttribute('style') || '';
        var tokens = /"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\/\*[\s\S]*?\*\/|\\[\s\S]|[();{}\[\]]/g;
        var result = [], start = 0, depth = 0, token;
        while ((token = tokens.exec(text)) !== null) {
            if ('([{'.indexOf(token[0]) >= 0) depth++;
            if (')]}'.indexOf(token[0]) >= 0 && depth) depth--;
            if (token[0] === ';' && depth === 0) {
                result.push(text.slice(start, token.index));
                start = tokens.lastIndex;
            }
        }
        result.push(text.slice(start));
        return result.filter(function (part) { return /\S/.test(part); });
    }

    function declarationName(part) {
        var match = /^\s*([-\w]+)\s*:/.exec(
            part.replace(/^\s*(?:\/\*[\s\S]*?\*\/\s*)*/, ''));
        return match ? match[1] : '';
    }

    /* Share descriptors between elements to keep large documents cheap. */
    var styleProto = {};
    var styleKeys = [
        'font-stretch font-feature-settings font-variation-settings zoom text-wrap color-scheme justify-self contain backface-visibility isolation resize text-decoration-line',
        'border-top-left-radius border-top-right-radius border-bottom-right-radius border-bottom-left-radius outline-offset scrollbar-width background-origin grid-area backdrop-filter text-rendering transform-style perspective',
        'grid-gap grid-column-gap grid-row-gap word-wrap inline-size min-inline-size max-inline-size margin-inline-start margin-inline-end padding-inline-start padding-inline-end inset-inline-start inset-inline-end border-inline-start border-inline-end border-inline-start-color border-inline-end-color border-inline-start-width border-inline-end-width border-inline-start-style border-inline-end-style block-size min-block-size max-block-size margin-block-start margin-block-end padding-block-start padding-block-end inset-block-start inset-block-end border-block-start border-block-end border-block-start-color border-block-end-color border-block-start-width border-block-end-width border-block-start-style border-block-end-style margin-inline padding-inline inset-inline border-inline-color border-inline-width border-inline-style margin-block padding-block inset-block border-block-color border-block-width border-block-style inset',
        'transform transform-origin box-shadow text-shadow transition',
        'transition-property transition-duration transition-delay transition-timing-function pointer-events',
        'user-select background-clip object-fit object-position text-overflow',
        'word-break overflow-wrap aspect-ratio filter grid-template-columns',
        'grid-template-rows grid-column grid-row grid-auto-flow grid-auto-rows',
        'animation animation-name animation-duration animation-delay animation-timing-function',
        'animation-iteration-count animation-direction animation-fill-mode animation-play-state touch-action',
        'appearance will-change clip-path fill stroke',
        'stroke-width',

        'azimuth background-attachment background-color background-image background-position background-repeat',
        'border-collapse border-spacing border-top-color border-right-color border-bottom-color border-left-color',
        'border-top-style border-right-style border-bottom-style border-left-style border-top-width border-right-width',
        'border-bottom-width border-left-width bottom caption-side clear clip',
        'color content counter-increment counter-reset cue-after cue-before',
        'cursor direction display elevation empty-cells float',
        'font-family font-size font-style font-variant font-weight height',
        'left letter-spacing line-height list-style-image list-style-position list-style-type',
        'margin-top margin-right margin-bottom margin-left max-height max-width',
        'min-height min-width orphans outline-color outline-style outline-width',
        'overflow-x padding-top padding-right padding-bottom padding-left page-break-after',
        'page-break-before page-break-inside pause-after pause-before pitch-range pitch',
        'play-during position quotes richness right speak-header',
        'speak-numeral speak-punctuation speak speech-rate stress table-layout',
        'text-align text-decoration text-indent text-transform top unicode-bidi',
        'vertical-align visibility voice-family volume white-space widows',
        'width word-spacing z-index opacity break-after break-before',
        'break-inside column-count column-fill column-gap column-rule-color column-rule-style',
        'column-rule-width column-span column-width writing-mode overflow-y box-sizing',
        'align-content align-items align-self flex-basis flex-direction flex-grow',
        'flex-shrink flex-wrap justify-content order fill-opacity stroke-opacity',
        'row-gap border-radius background-size margin padding border',
        'border-top border-left border-right border-bottom border-color border-width',
        'border-style background overflow font list-style outline',
        'flex flex-flow gap columns column-rule'
    ].join(' ').split(' ');
    styleKeys.forEach(function (key) {
        var prop = key.replace(/-([a-z])/g, function (_, c) { return c.toUpperCase(); });
        function expose(name) {
            Object.defineProperty(styleProto, name, {
                get: function () { return this.getPropertyValue(key); },
                set: function (v) { this.setProperty(key, v); }
            });
        }
        expose(prop);
        if (key === 'float') expose('cssFloat');
        if (prop !== key) expose(key);
    });

    function propertyName(name) {
        name = String(name).trim();
        return name.slice(0, 2) === '--' ? name : name.toLowerCase();
    }

    function winningDeclaration(el, name) {
        var parts = declarations(el), best = '';
        name = propertyName(name);
        for (var i = 0; i < parts.length; i++) {
            if (propertyName(declarationName(parts[i])) !== name) continue;
            if (!/!\s*important\s*$/i.test(best) || /!\s*important\s*$/i.test(parts[i]))
                best = parts[i];
        }
        return best;
    }

    function getStyle(el) {
        if (el.__nsStyleObj) return el.__nsStyleObj;
        var obj = {
            setProperty: function (name, value, priority) {
                name = String(name).trim();
                if (!/^[-\w]+$/.test(name)) return;
                if (name.slice(0, 2) !== '--') name = name.toLowerCase();
                if (priority && String(priority).toLowerCase() !== 'important') return;
                var parts = declarations(el).filter(function (part) {
                    var key = declarationName(part);
                    return (key.slice(0, 2) === '--' ? key : key.toLowerCase()) !== name;
                });
                if (value !== null && value !== undefined && value !== '') {
                    var strVal;
                    if (typeof value === 'number') {
                        if (!isFinite(value)) return;
                        strVal = (Math.abs(value) < 1e-4 && value !== 0) ? '0' : String(value);
                        if (strVal.indexOf('e') >= 0 || strVal.indexOf('E') >= 0) {
                            strVal = value.toFixed(6).replace(/\.?0+$/, '');
                        }
                    } else {
                        strVal = String(value);
                        if (name === 'opacity' && /^[+-]?\d*\.?\d+[eE][+-]?\d+$/.test(strVal.trim())) {
                            var numVal = Number(strVal);
                            strVal = (!isFinite(numVal) || Math.abs(numVal) < 1e-4) ? '0' : numVal.toFixed(6).replace(/\.?0+$/, '');
                        }
                    }
                    parts.push(name + ':' + strVal + (priority ? ' !important' : ''));
                }
                var cssText = parts.join(';');
                if (cssText !== (el.getAttribute('style') || ''))
                    el.setAttribute('style', cssText);
            },
            removeProperty: function (name) {
                var previous = this.getPropertyValue(name);
                this.setProperty(name, '');
                return previous;
            },
            getPropertyValue: function (name) {
                return winningDeclaration(el, name).replace(/^\s*(?:\/\*[\s\S]*?\*\/\s*)*[-\w]+\s*:/, '')
                    .replace(/\s*!\s*important\s*$/i, '').trim();
            },
            getPropertyPriority: function (name) {
                return /!\s*important\s*$/i.test(winningDeclaration(el, name)) ? 'important' : '';
            },
            get length() { return declarations(el).length; },
            get cssText() { return el.getAttribute('style') || ''; },
            set cssText(value) { el.setAttribute('style', String(value)); },
            item: function (i) { return declarationName(declarations(el)[i] || ''); }
        };

        if (Object.setPrototypeOf) Object.setPrototypeOf(obj, styleProto);
        else obj.__proto__ = styleProto;
        ['X', 'Y'].forEach(function (axis, index) {
            Object.defineProperty(obj, 'backgroundPosition' + axis, {
                get: function () {
                    return obj.backgroundPosition.split(/\s+/)[index] || '';
                },
                set: function (value) {
                    var parts = obj.backgroundPosition.split(/\s+/);
                    parts[index] = value;
                    obj.backgroundPosition = parts[0] || parts[1] ?
                        (parts[0] || '0%') + ' ' + (parts[1] || '0%') : '';
                }
            });
        });
        el.__nsStyleObj = obj;
        return obj;
    }

    // HTMLElement's native accessor is non-configurable.
    Object.defineProperty(window, '__nsGetInlineStyle', { value: getStyle });

    Object.defineProperty(window, '__nsComputedStyle', {
        value: function (el, snapshot) {
            var inline = getStyle(el), result = Object.create(null), keys = [];
            styleKeys.forEach(function (key) {
                var prop = key.replace(/-([a-z])/g, function (_, c) { return c.toUpperCase(); });
                var value = prop in snapshot ? snapshot[prop] : '';
                if (value !== '') {
                    result[prop] = result[key] = value;
                    keys.push(key);
                }
            });
            for (var i = 0; i < inline.length; i++) {
                var key = inline.item(i);
                if (!key || key in result) continue;
                var prop = key.indexOf('--') === 0 ? key :
                    key.replace(/-([a-z])/g, function (_, c) { return c.toUpperCase(); });
                if (prop in result) continue;
                result[key] = result[prop] = inline.getPropertyValue(key);
                keys.push(key);
            }
            result.length = keys.length;
            result.item = function (index) { return keys[index] || ''; };
            result.getPropertyValue = function (name) {
                return typeof result[name] === 'string' ? result[name] : '';
            };
            result.getPropertyPriority = function () { return ''; };
            return Object.freeze(result);
        }
    });

    /* Tokenise once per query. Delimiters in strings and attribute
     * selectors are data, not descendant combinators or list separators. */
    function selectors(input) {
        var groups = [], group = [], buf = '', relation = '', depth = 0, quote = '';
        function flush() {
            if (!buf) return;
            group.push({ text: buf, relation: relation });
            relation = ' ';
            buf = '';
        }
        for (var i = 0; i < input.length; i++) {
            var c = input.charAt(i);
            if (c === '\\') { buf += c + input.charAt(++i); continue; }
            if (quote) { if (c === quote) quote = ''; }
            else if (c === '"' || c === "'") quote = c;
            else if (c === '[' || c === '(') depth++;
            else if (c === ']' || c === ')') depth--;
            else if (!depth && /[\s,>+~]/.test(c)) {
                flush();
                if (c === ',') { groups.push(group); group = []; relation = ''; }
                else if (!/\s/.test(c)) relation = c;
                continue;
            }
            buf += c;
        }
        flush();
        if (depth || quote) return [];
        groups.push(group);
        return groups;
    }

    function attrTest(el, m) {
        if (!el.hasAttribute(m[1])) return false;
        if (!m[2]) return true;
        var a = String(el.getAttribute(m[1])), b = m[4] || m[5] || '';
        if (m[6]) { a = a.toLowerCase(); b = b.toLowerCase(); }
        switch (m[2]) {
        case '=': return a === b;
        case '|=': return a === b || a.indexOf(b + '-') === 0;
        case '~=': return !!b && a.split(/\s+/).indexOf(b) >= 0;
        case '^=': return !!b && a.indexOf(b) === 0;
        case '$=': return !!b && a.slice(-b.length) === b;
        case '*=': return !!b && a.indexOf(b) >= 0;
        }
        return false;
    }

    function nth(index, expr) {
        expr = String(expr).replace(/\s/g, '').toLowerCase();
        if (expr === 'odd') return index % 2 === 1;
        if (expr === 'even') return index % 2 === 0;
        var m = /^([+-]?\d*)n([+-]\d+)?$/.exec(expr);
        if (!m) return index === Number(expr);
        var a = Number(m[1] === '-' ? -1 : m[1] === '+' || !m[1] ? 1 : m[1]);
        var delta = index - Number(m[2] || 0);
        return a ? delta % a === 0 && delta / a >= 0 : delta === 0;
    }

    function pseudo(el, name, arg, scope) {
        switch (name) {
        case 'scope': return el === scope;
        case 'root': return el === doc.documentElement;
        case 'checked': return !!(el.checked || el.selected);
        case 'disabled': case 'enabled':
            return /^(input|select|option|optgroup|button|textarea|fieldset)$/i.test(el.nodeName) &&
                (!!el.disabled || el.hasAttribute('disabled')) === (name === 'disabled');
        case 'required': case 'optional':
            return /^(input|select|textarea)$/i.test(el.nodeName) &&
                el.hasAttribute('required') === (name === 'required');
        case 'link': case 'any-link':
            return /^(a|area)$/i.test(el.nodeName) && el.hasAttribute('href');
        case 'empty':
            for (var c = el.firstChild; c; c = c.nextSibling)
                if (c.nodeType === 1 || c.nodeType === 3 && c.nodeValue) return false;
            return true;
        case 'not': case 'is': case 'where':
            return !!arg && any(el, selectors(arg), scope) !== (name === 'not');
        }
        if (!/^(only|first|last|nth|nth-last)-(child|of-type)$/.test(name)) return false;
        var same = /of-type$/.test(name), before = 0, after = 0, s;
        for (s = el.previousElementSibling; s; s = s.previousElementSibling)
            if (!same || el.nodeName === s.nodeName) before++;
        for (s = el.nextElementSibling; s; s = s.nextElementSibling)
            if (!same || el.nodeName === s.nodeName) after++;
        if (name.indexOf('only') === 0) return !before && !after;
        return nth(1 + (name.indexOf('last') >= 0 ? after : before),
            name.indexOf('nth') === 0 ? arg : 1);
    }

    function compound(el, text, scope) {
        if (!el || el.nodeType !== 1) return false;
        var m = /^(\*|[-\w\u0080-\uffff]+)/.exec(text);
        if (m) {
            if (m[0] !== '*' && m[0].toLowerCase() !== String(el.nodeName).toLowerCase()) return false;
            text = text.slice(m[0].length);
        }
        while (text) {
            if ((m = /^([.#])((?:\\.|[-\w\u0080-\uffff])+)/.exec(text))) {
                var key = m[2].replace(/\\(.)/g, '$1');
                if (m[1] === '#' ? el.id !== key :
                    String(el.className || '').split(/\s+/).indexOf(key) < 0) return false;
            } else if ((m = /^\[\s*([-\w:]+)\s*(?:([~|^$*]?=)\s*(?:(["'])(.*?)\3|([^\s\]]+))\s*(i)?)?\s*\]/i.exec(text))) {
                if (!attrTest(el, m)) return false;
            } else if ((m = /^:([-\w]+)(?:\(([^()]*)\))?/.exec(text))) {
                if (!pseudo(el, m[1].toLowerCase(), m[2], scope)) return false;
            } else return false;
            text = text.slice(m[0].length);
        }
        return true;
    }

    function chain(el, group, i, scope) {
        if (i < 0 || !compound(el, group[i].text, scope)) return false;
        if (!i) return true;
        var op = group[i].relation;
        var step = op === '+' || op === '~' ? 'previousElementSibling' : 'parentElement';
        for (var p = el[step]; p; p = p[step]) {
            if (chain(p, group, i - 1, scope)) return true;
            if (op === '+' || op === '>') break;
        }
        return false;
    }

    function any(el, groups, scope) {
        for (var i = 0; i < groups.length; i++)
            if (chain(el, groups[i], groups[i].length - 1, scope)) return true;
        return false;
    }

    Object.defineProperty(window, '__nsMatches', {
        value: function (el, selector) { return any(el, selectors(String(selector)), el); }
    });

    function queryAll(root, selector) {
        var groups = selectors(String(selector));
        var scope = root === doc ? doc.documentElement : root;
        return eachElement(root, '*', []).filter(function (el) {
            return any(el, groups, scope);
        });
    }

    function queryOne(root, selector) {
        var all = queryAll(root, selector);
        return all.length ? all[0] : null;
    }

    // The generated prototype methods are read-only stubs.
    Object.defineProperties(doc, {
        querySelector: {
            value: function (s) { return queryOne(this, s); },
            writable: true, configurable: true, enumerable: true
        },
        querySelectorAll: {
            value: function (s) { return makeCollection(queryAll(this, s)); },
            writable: true, configurable: true, enumerable: true
        }
    });

    function byClass(root, cls) {
        var required = String(cls).trim().split(/\s+/);
        if (!required[0]) return makeCollection([]);
        return makeCollection(eachElement(root, '*', []).filter(function (el) {
            var names = String(el.className || '').split(/\s+/);
            return required.every(function (token) { return names.indexOf(token) >= 0; });
        }));
    }

    /* Use the prototype which owns getAttribute, not the first HTML
     * subtype that happens to inherit getElementsByTagName. */
    var eproto = Object.getPrototypeOf(doc.createElement('div'));
    while (eproto && !Object.prototype.hasOwnProperty.call(eproto, 'getAttribute'))
        eproto = Object.getPrototypeOf(eproto);
    function install(target, key, fn) {
        if (!target) return;
        try {
            Object.defineProperty(target, key, {
                value: fn, configurable: true, writable: true
            });
        } catch (ignore) {}
    }
    install(eproto, 'querySelector', function (s) { return queryOne(this, s); });
    install(eproto, 'querySelectorAll', function (s) {
        return makeCollection(queryAll(this, s));
    });
    if (typeof doc.getElementsByTagName !== 'function') {
        install(doc, 'getElementsByTagName', function (tag) {
            return makeCollection(eachElement(doc, tag, []));
        });
    }
    install(eproto, 'getElementsByTagName', function (tag) {
        return makeCollection(eachElement(this, tag, []));
    });
    install(eproto, 'getElementsByClassName', function (cls) { return byClass(this, cls); });
    install(doc, 'getElementsByClassName', function (cls) { return byClass(doc, cls); });
    try {
        installCollection('scripts', 'script');
        installCollection('links', 'a[href], area[href]');
        installCollection('anchors', 'a[name]');
        installCollection('embeds', 'embed');
        function installCollection(key, selector) {
            try {
                Object.defineProperty(doc, key, {
                    get: function () { return makeCollection(queryAll(doc, selector)); },
                    configurable: true
                });
            } catch (ignore) {}
        }
        Object.defineProperty(doc, 'images', {
            get: function () { return makeCollection(eachElement(doc, 'img', [])); },
            configurable: true
        });
        Object.defineProperty(doc, 'forms', {
            get: function () { return makeCollection(eachElement(doc, 'form', [])); },
            configurable: true
        });
    } catch (e) {}

    /* requestAnimationFrame and its historical WebKit alias. */
    try {
        if (!window.requestAnimationFrame) {
            window.requestAnimationFrame = function (cb) {
                return window.setTimeout(function () { cb(Date.now()); }, 16);
            };
        }
        if (!window.webkitRequestAnimationFrame)
            window.webkitRequestAnimationFrame = window.requestAnimationFrame;
        if (!window.cancelAnimationFrame)
            window.cancelAnimationFrame = window.clearTimeout;
        if (!window.webkitCancelAnimationFrame)
            window.webkitCancelAnimationFrame = window.cancelAnimationFrame;
    } catch (e) {}

    /* Legacy Image() constructor used for sprite preloading.
     * NetSurf only fetches image contents for elements present in the box tree,
     * so detached Image() instances are parked in an off-screen pool once body exists. */
    try {
        if (typeof window.Image === 'undefined') {
            var __nsImgPending = [];
            var __nsImgPool = null;
            var __nsFlushImgs = function () {
                try {
                    var body = doc.body;
                    if (!body) return;
                    if (!__nsImgPool) {
                        __nsImgPool = doc.createElement('div');
                        __nsImgPool.setAttribute('style',
                            'position:fixed;left:-9999px;top:-9999px;width:1px;height:1px;overflow:hidden;visibility:hidden;pointer-events:none;');
                        body.appendChild(__nsImgPool);
                    }
                    while (__nsImgPending.length > 0) {
                        var im = __nsImgPending.shift();
                        if (im && !im.parentNode) {
                            __nsImgPool.appendChild(im);
                        }
                    }
                } catch (e) {}
            };
            if (doc.addEventListener) {
                doc.addEventListener('DOMContentLoaded', __nsFlushImgs, false);
            }
            if (window.addEventListener) {
                window.addEventListener('load', __nsFlushImgs, false);
            }
            window.Image = function (w, h) {
                var img = doc.createElement('img');
                if (w) img.width = w;
                if (h) img.height = h;
                __nsImgPending.push(img);
                if (doc.body) {
                    __nsFlushImgs();
                } else {
                    try { window.setTimeout(__nsFlushImgs, 0); } catch (e) {}
                }
                return img;
            };
        }
    } catch (e) {}

    /* KeyboardEvent.keyCode / which for old games. */
    try {
        if (typeof KeyboardEvent !== 'undefined' && KeyboardEvent.prototype) {
            var kp = KeyboardEvent.prototype;
            var keys = { ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39,
                ArrowDown: 40, Enter: 13, Escape: 27, Backspace: 8,
                Tab: 9, ' ': 32, Shift: 16, Control: 17, Alt: 18 };
            if (!('keyCode' in kp)) {
                Object.defineProperty(kp, 'keyCode', {
                    get: function () {
                        if (this.key && keys[this.key]) return keys[this.key];
                        if (this.key && this.key.length === 1)
                            return this.key.charCodeAt(0);
                        return 0;
                    }
                });
            }
            if (!('which' in kp)) {
                Object.defineProperty(kp, 'which', {
                    get: function () { return this.keyCode || 0; }
                });
            }
        }
    } catch (e) {}

    /* Viewport globals used by canvas games. */
    try {
        if (typeof window.innerWidth === 'undefined') window.innerWidth = 320;
        if (typeof window.innerHeight === 'undefined') window.innerHeight = 480;
        if (typeof window.devicePixelRatio === 'undefined') window.devicePixelRatio = 1;
    } catch (e) {}

    /* localStorage: in-memory store that lives as long as the document.
     * NetSurf has no Storage implementation (html.idl declares
     * localStorage/sessionStorage but no .bnd binds them) and this port
     * has nowhere writable to persist to, so nothing survives a reload.
     * Values are kept in a JSON object: a future persistence hook can
     * read window.__nsLocalStorageJSON after the page and feed it back
     * on load. */
    try {
        if (typeof window.localStorage === 'undefined') {
            var lsData = {};
            try { lsData = JSON.parse(window.__nsLocalStorageJSON || '{}') || {}; } catch (e) { lsData = {}; }
            var lsKeys = function () {
                var keys = [];
                for (var k in lsData) {
                    if (Object.prototype.hasOwnProperty.call(lsData, k)) keys.push(k);
                }
                return keys;
            };
            var lsSave = function () {
                try { window.__nsLocalStorageJSON = JSON.stringify(lsData); } catch (e) {}
            };
            window.localStorage = {
                getItem: function (k) {
                    k = String(k);
                    return Object.prototype.hasOwnProperty.call(lsData, k) ? String(lsData[k]) : null;
                },
                setItem: function (k, v) { lsData[String(k)] = String(v); lsSave(); },
                removeItem: function (k) { delete lsData[String(k)]; lsSave(); },
                clear: function () { lsData = {}; lsSave(); },
                key: function (i) {
                    var keys = lsKeys();
                    return i >= 0 && i < keys.length ? keys[i] : null;
                }
            };
            try {
                Object.defineProperty(window.localStorage, 'length', {
                    get: function () { return lsKeys().length; },
                    configurable: true
                });
            } catch (e) {
                window.localStorage.length = 0;
            }
            lsSave();
        }
    } catch (e) {}

    try {
        if (typeof doc.lastModified === 'undefined')
            doc.lastModified = new Date().toString();
    } catch (e) {}
})();

/* Old games pass strings to setTimeout/setInterval. */
(function () {
    try {
        var nativeTimeout = window.setTimeout;
        var nativeInterval = window.setInterval;
        if (nativeTimeout) {
            window.setTimeout = function (fn, delay) {
                var args = Array.prototype.slice.call(arguments, 2);
                if (typeof fn === 'string') {
                    var code = fn;
                    fn = function () { eval(code); };
                }
                return nativeTimeout.apply(window, [fn, delay].concat(args));
            };
        }
        if (nativeInterval) {
            window.setInterval = function (fn, delay) {
                var args = Array.prototype.slice.call(arguments, 2);
                if (typeof fn === 'string') {
                    var code = fn;
                    fn = function () { eval(code); };
                }
                return nativeInterval.apply(window, [fn, delay].concat(args));
            };
        }
    } catch (e) {}
})();

/*
 * Second compatibility layer: named form/element access, touch aliases,
 * box metrics and computed-style stubs.
 */
(function () {
    var doc;
    try { doc = document; } catch (e) { return; }
    if (!doc) return;

    function eachElement(root, tag, out) {
        var child = root ? root.firstChild : null;
        tag = tag ? String(tag).toLowerCase() : '';
        while (child) {
            if (child.nodeType === 1) {
                var name = child.nodeName ? String(child.nodeName).toLowerCase() : '';
                if (!tag || tag === '*' || name === tag) out.push(child);
                eachElement(child, tag, out);
            }
            child = child.nextSibling;
        }
        return out;
    }

    function byName(root, name) {
        var all = eachElement(root, '*', []);
        for (var i = 0; i < all.length; i++) {
            var el = all[i];
            if (el.id === name) return el;
            try {
                if (el.getAttribute('name') === name) return el;
            } catch (e) {}
        }
        return null;
    }

    function wrapNamed(el) {
        if (!el || el.nodeType !== 1) return el;
        try {
            if (el.__nsNamedProxy) return el.__nsNamedProxy;
            var p = new Proxy(el, {
                get: function (target, prop) {
                    if (prop in target) {
                        var v = target[prop];
                        return typeof v === 'function' ? v.bind(target) : v;
                    }
                    if (typeof prop === 'string') {
                        var found = byName(target, prop);
                        if (found) return wrapNamed(found);
                    }
                    return undefined;
                },
                set: function (target, prop, value) {
                    target[prop] = value;
                    return true;
                }
            });
            el.__nsNamedProxy = p;
            return p;
        } catch (e) {
            return el;
        }
    }

    function installNamed() {
        // Named document access is for specific HTML elements. Let the
        // native NodeList filter in C instead of wrapping the entire DOM.
        var all = [];
        ['form', 'iframe', 'embed', 'object', 'img'].forEach(function (tag) {
            var nodes = doc.getElementsByTagName(tag);
            for (var k = 0, count = nodes.length; k < count; k++)
                all.push(nodes.item(k));
        });
        for (var i = 0; i < all.length; i++) {
            var el = all[i];
            var names = [];
            try { if (el.id) names.push(el.id); } catch (e) {}
            try {
                var n = el.getAttribute('name');
                if (n) names.push(n);
            } catch (e) {}
            for (var j = 0; j < names.length; j++) {
                var name = names[j];
                if (!name || name === 'document' || name === 'window') continue;
                try {
                    if (name in doc) continue;
                    Object.defineProperty(doc, name, {
                        get: (function (target) {
                            return function () { return wrapNamed(target); };
                        })(el),
                        configurable: true
                    });
                } catch (e) {}
            }
        }
    }

    try {
        if (window.addEventListener)
            window.addEventListener('load', function () { setTimeout(installNamed, 0); }, false);
        if (doc.addEventListener)
            doc.addEventListener('DOMContentLoaded', function () { setTimeout(installNamed, 0); }, false);
    } catch (e) {}


    /* Touch events are exposed as mouse events with touch-like payloads. */
    function makeTouch(ev) {
        var x = 0, y = 0;
        try { x = ev.clientX || 0; y = ev.clientY || 0; } catch (e) {}
        return {
            identifier: 0,
            target: ev.target,
            clientX: x,
            clientY: y,
            pageX: x + (window.scrollX || 0),
            pageY: y + (window.scrollY || 0),
            screenX: x,
            screenY: y
        };
    }

    var touchMap = {
        touchstart: 'mousedown',
        touchmove: 'mousemove',
        touchend: 'mouseup',
        touchcancel: 'mouseleave'
    };
    var touchWrappers = [];

    function wrapTouch(listener, type) {
        var fn = listener;
        if (typeof fn !== 'function' && listener && listener.handleEvent)
            fn = function (e) { return listener.handleEvent(e); };
        if (typeof fn !== 'function') return listener;
        return function (ev) {
            var touch = makeTouch(ev);
            var active = (type === 'touchstart' || type === 'touchmove');
            var fake = {
                type: type,
                target: ev.target,
                currentTarget: ev.currentTarget,
                touches: active ? [touch] : [],
                targetTouches: active ? [touch] : [],
                changedTouches: [touch],
                preventDefault: function () { try { ev.preventDefault(); } catch (e) {} },
                stopPropagation: function () { try { ev.stopPropagation(); } catch (e) {} },
                stopImmediatePropagation: function () { try { ev.stopImmediatePropagation(); } catch (e) {} }
            };
            try { return fn.call(this, fake); } catch (e) { throw e; }
        };
    }

    function findEventProto(obj) {
        var p = Object.getPrototypeOf(obj);
        while (p) {
            if (typeof p.addEventListener === 'function') return p;
            p = Object.getPrototypeOf(p);
        }
        return null;
    }

    try {
        var evProto = findEventProto(doc);
        if (evProto) {
            var add = evProto.addEventListener;
            var rem = evProto.removeEventListener;
            var captureOf = function (o) {
                return (typeof o === 'object' && o !== null) ? !!o.capture : !!o;
            };
            evProto.addEventListener = function (type, listener, opts) {
                var cap = captureOf(opts);
                if (touchMap[type]) {
                    var wrapped = wrapTouch(listener, type);
                    touchWrappers.push({ target: this, type: type, listener: listener, wrapped: wrapped });
                    return add.call(this, touchMap[type], wrapped, cap);
                }
                return add.call(this, type, listener, cap);
            };
            evProto.removeEventListener = function (type, listener, opts) {
                var cap = captureOf(opts);
                if (touchMap[type]) {
                    for (var i = 0; i < touchWrappers.length; i++) {
                        var w = touchWrappers[i];
                        if (w.target === this && w.type === type && w.listener === listener) {
                            touchWrappers.splice(i, 1);
                            return rem.call(this, touchMap[type], w.wrapped, cap);
                        }
                    }
                    return;
                }
                return rem.call(this, type, listener, cap);
            };
        }
    } catch (e) {}

    try {
        if (!window.getComputedStyle) {
            window.getComputedStyle = function (el) {
                try { return el.style; } catch (e) { return {}; }
            };
        }
    } catch (e) {}

    try {
        if (!('scrollX' in window)) window.scrollX = 0;
        if (!('scrollY' in window)) window.scrollY = 0;
        if (!('pageXOffset' in window)) window.pageXOffset = 0;
        if (!('pageYOffset' in window)) window.pageYOffset = 0;
    } catch (e) {}

    try {
        if (!('all' in doc)) {
            Object.defineProperty(doc, 'all', {
                get: function () {
                    var list = eachElement(doc, '*', []);
                    list.item = function (i) { return this[i] || null; };
                    list.namedItem = function (n) { return byName(doc, n); };
                    return list;
                },
                configurable: true
            });
        }
        if (!('layers' in doc)) doc.layers = [];
    } catch (e) {}

    try {
        if (typeof window.Audio === 'undefined') {
            window.Audio = function (src) {
                var a = { src: src || '', volume: 1, currentTime: 0,
                    play: function () {}, pause: function () {}, load: function () {},
                    addEventListener: function () {}, removeEventListener: function () {} };
                return a;
            };
        }
    } catch (e) {}
})();

/* Third pass: form child names and mouse coordinates. */
(function () {
    var doc;
    try { doc = document; } catch (e) { return; }
    if (!doc) return;

    function eachElement(root, out) {
        var child = root ? root.firstChild : null;
        while (child) {
            if (child.nodeType === 1) {
                out.push(child);
                eachElement(child, out);
            }
            child = child.nextSibling;
        }
        return out;
    }

    function collection(list) {
        list.item = function (i) { return this[i] || null; };
        list.namedItem = function (n) {
            for (var i = 0; i < this.length; i++) {
                var el = this[i];
                if (el.id === n) return el;
                try { if (el.getAttribute('name') === n) return el; } catch (e) {}
            }
            return null;
        };
        return list;
    }

    function wrapNamed(el) {
        if (!el || el.nodeType !== 1) return el;
        try {
            if (el.__nsNamedProxy) return el.__nsNamedProxy;
            var p = new Proxy(el, {
                get: function (target, prop) {
                    if (prop in target) {
                        var v = target[prop];
                        return typeof v === 'function' ? v.bind(target) : v;
                    }
                    if (typeof prop === 'string') {
                        var all = eachElement(target, []);
                        for (var i = 0; i < all.length; i++) {
                            var c = all[i];
                            if (c.id === prop) return wrapNamed(c);
                            try { if (c.getAttribute('name') === prop) return wrapNamed(c); } catch (e) {}
                        }
                    }
                    return undefined;
                },
                set: function (target, prop, value) { target[prop] = value; return true; }
            });
            el.__nsNamedProxy = p;
            return p;
        } catch (e) { return el; }
    }

    function installFormNames() {
        var forms = doc.getElementsByTagName('form');
        for (var f = 0, count = forms.length; f < count; f++) {
            var form = forms.item(f);
            if (!form || !form.nodeName || String(form.nodeName).toLowerCase() !== 'form')
                continue;
            var fnames = [];
            try { var fn = form.getAttribute('name'); if (fn) fnames.push(fn); } catch (e) {}
            try { if (form.id) fnames.push(form.id); } catch (e) {}
            for (var fi = 0; fi < fnames.length; fi++) {
                var fname = fnames[fi];
                if (!fname) continue;
                try {
                    if (!(fname in doc)) {
                        Object.defineProperty(doc, fname, {
                            get: (function (target) {
                                return function () { return wrapNamed(target); };
                            })(form),
                            configurable: true
                        });
                    }
                } catch (e) {}
            }
            var kids = eachElement(form, []);
            for (var i = 0; i < kids.length; i++) {
                var el = kids[i];
                var names = [];
                try { if (el.id) names.push(el.id); } catch (e) {}
                try {
                    var n = el.getAttribute('name');
                    if (n) names.push(n);
                } catch (e) {}
                for (var j = 0; j < names.length; j++) {
                    var name = names[j];
                    if (!name) continue;
                    try {
                        if (name in form) continue;
                        Object.defineProperty(form, name, {
                            get: (function (target) {
                                return function () { return wrapNamed(target); };
                            })(el),
                            configurable: true
                        });
                    } catch (e) {}
                }
            }
        }
        /* Legacy DOM Level 0: named <img> elements accessible as document[imgName]. */
        var imgs = doc.getElementsByTagName('img');
        for (var k = 0, icount = imgs.length; k < icount; k++) {
            var img = imgs.item(k);
            if (!img) continue;
            var iname = null;
            try { iname = img.getAttribute('name'); } catch (e) {}
            if (!iname) continue;
            try {
                if (!(iname in doc)) {
                    Object.defineProperty(doc, iname, {
                        get: (function (target) { return function () { return target; }; })(img),
                        configurable: true
                    });
                }
            } catch (e) {}
        }
    }

    /* Refresh named form/image accessors after document.write/writeln emits them. */
    try {
        if (typeof doc.write === 'function') {
            var origDocWrite = doc.write;
            doc.write = function () {
                var res = origDocWrite.apply(this, arguments);
                for (var i = 0; i < arguments.length; i++) {
                    var s = String(arguments[i]);
                    if (s.indexOf('name=') >= 0 || s.indexOf('NAME=') >= 0 || s.indexOf('<form') >= 0 || s.indexOf('<FORM') >= 0) {
                        try { installFormNames(); } catch (e) {}
                        break;
                    }
                }
                return res;
            };
        }
        if (typeof doc.writeln === 'function') {
            var origDocWriteln = doc.writeln;
            doc.writeln = function () {
                var res = origDocWriteln.apply(this, arguments);
                for (var i = 0; i < arguments.length; i++) {
                    var s = String(arguments[i]);
                    if (s.indexOf('name=') >= 0 || s.indexOf('NAME=') >= 0 || s.indexOf('<form') >= 0 || s.indexOf('<FORM') >= 0) {
                        try { installFormNames(); } catch (e) {}
                        break;
                    }
                }
                return res;
            };
        }
    } catch (e) {}

    try {
        if (!('lastModified' in doc) || doc.lastModified === undefined) {
            Object.defineProperty(doc, 'lastModified', {
                get: function () { return ''; },
                configurable: true
            });
        }
    } catch (e) {}

    if (doc.addEventListener)
        doc.addEventListener('DOMContentLoaded', installFormNames, false);
    if (window.addEventListener)
        window.addEventListener('load', installFormNames, false);

    try {
        var test = doc.createElement('div');
        var proto = Object.getPrototypeOf(test);
        while (proto) {
            if (typeof proto.addEventListener === 'function') break;
            proto = Object.getPrototypeOf(proto);
        }
        if (proto) {
            if (!('getElementsByName' in proto)) {
                proto.getElementsByName = function (name) {
                    var all = eachElement(this, []);
                    var out = [];
                    for (var i = 0; i < all.length; i++) {
                        try {
                            if (all[i].getAttribute('name') === name) out.push(all[i]);
                        } catch (e) {}
                    }
                    return collection(out);
                };
            }
        }
    } catch (e) {}

    try {
        var mp = null;
        if (typeof MouseEvent !== 'undefined')
            mp = MouseEvent.prototype;
        if (!mp) {
            try { mp = Object.getPrototypeOf(doc.createEvent('MouseEvent')); } catch (e) {}
        }
        if (mp) {
            if (!('pageX' in mp)) {
                Object.defineProperty(mp, 'pageX', {
                    get: function () { return (this.clientX || 0) + (window.scrollX || 0); },
                    configurable: true
                });
            }
            if (!('pageY' in mp)) {
                Object.defineProperty(mp, 'pageY', {
                    get: function () { return (this.clientY || 0) + (window.scrollY || 0); },
                    configurable: true
                });
            }
            if (!('offsetX' in mp)) {
                Object.defineProperty(mp, 'offsetX', {
                    get: function () {
                        var cx = this.clientX || 0;
                        try {
                            if (this.target && typeof this.target.getBoundingClientRect === 'function') {
                                return Math.round(cx - this.target.getBoundingClientRect().left);
                            }
                        } catch (e) {}
                        return cx;
                    },
                    configurable: true
                });
            }
            if (!('offsetY' in mp)) {
                Object.defineProperty(mp, 'offsetY', {
                    get: function () {
                        var cy = this.clientY || 0;
                        try {
                            if (this.target && typeof this.target.getBoundingClientRect === 'function') {
                                return Math.round(cy - this.target.getBoundingClientRect().top);
                            }
                        } catch (e) {}
                        return cy;
                    },
                    configurable: true
                });
            }
            if (!('which' in mp)) {
                Object.defineProperty(mp, 'which', {
                    get: function () { return (this.button || 0) + 1; },
                    configurable: true
                });
            }
        }
    } catch (e) {}

    /* Per HTML Living Standard, clearTimeout/clearInterval with undefined/null/NaN is a no-op. */
    try {
        if (typeof window.clearTimeout === 'function') {
            var origClearTimeout = window.clearTimeout;
            window.clearTimeout = function (id) {
                if (typeof id !== 'number' || !isFinite(id)) return;
                return origClearTimeout.call(window, id);
            };
        }
        if (typeof window.clearInterval === 'function') {
            var origClearInterval = window.clearInterval;
            window.clearInterval = function (id) {
                if (typeof id !== 'number' || !isFinite(id)) return;
                return origClearInterval.call(window, id);
            };
        }
    } catch (e) {}


    try {
        if (!window.matchMedia) {
            window.matchMedia = function () {
                return { matches: false, addListener: function () {},
                         removeListener: function () {}, media: '' };
            };
        }
    } catch (e) {}
})();

/* Fourth pass: legacy scroll properties and screen geometry. */
(function () {
    var doc;
    try { doc = document; } catch (e) { return; }
    if (!doc) return;

    try {
        var proto = Object.getPrototypeOf(doc.createElement('div'));
        while (proto) {
            if (typeof proto.addEventListener === 'function') break;
            proto = Object.getPrototypeOf(proto);
        }
        if (proto) {
            if (!('scrollTop' in proto)) {
                Object.defineProperty(proto, 'scrollTop', {
                    get: function () { return this.__nsScrollTop || 0; },
                    set: function (v) {
                        this.__nsScrollTop = v || 0;
                        try { window.scrollY = v || 0; } catch (e) {}
                        try { window.scrollTo(0, v || 0); } catch (e) {}
                    },
                    configurable: true
                });
            }
            if (!('scrollLeft' in proto)) {
                Object.defineProperty(proto, 'scrollLeft', {
                    get: function () { return this.__nsScrollLeft || 0; },
                    set: function (v) {
                        this.__nsScrollLeft = v || 0;
                        try { window.scrollX = v || 0; } catch (e) {}
                        try { window.scrollTo(v || 0, 0); } catch (e) {}
                    },
                    configurable: true
                });
            }
        }
    } catch (e) {}

    try {
        if (typeof window.screen === 'undefined') {
            window.screen = { width: 320, height: 240,
                availWidth: 320, availHeight: 240, availLeft: 0, availTop: 0, colorDepth: 24, pixelDepth: 24 };
        }
        if (typeof window.orientation === 'undefined')
            window.orientation = 0;
    } catch (e) {}
})();

/* ES6 builtins that Duktape does not provide: globalThis, Map, Set,
 * WeakMap and WeakSet. Kept in ES5 syntax. */
(function () {
    var g = this;
    if (!g) return;
    if (typeof g.globalThis === 'undefined') g.globalThis = g;

    function indexOfKey(list, key) {
        for (var i = 0; i < list.length; i++) {
            var item = list[i];
            if (item === key || (item !== item && key !== key)) return i;
        }
        return -1;
    }

    if (typeof g.Map === 'undefined') {
        var Map = function (entries) {
            this._keys = [];
            this._values = [];
            this.size = 0;
            if (entries && typeof entries.length === 'number') {
                for (var i = 0; i < entries.length; i++)
                    this.set(entries[i][0], entries[i][1]);
            }
        };
        Map.prototype.get = function (key) {
            var i = indexOfKey(this._keys, key);
            return i < 0 ? undefined : this._values[i];
        };
        Map.prototype.has = function (key) {
            return indexOfKey(this._keys, key) >= 0;
        };
        Map.prototype.set = function (key, value) {
            var i = indexOfKey(this._keys, key);
            if (i < 0) {
                this._keys.push(key);
                this._values.push(value);
            } else {
                this._values[i] = value;
            }
            this.size = this._keys.length;
            return this;
        };
        Map.prototype['delete'] = function (key) {
            var i = indexOfKey(this._keys, key);
            if (i < 0) return false;
            this._keys.splice(i, 1);
            this._values.splice(i, 1);
            this.size = this._keys.length;
            return true;
        };
        Map.prototype.clear = function () {
            this._keys = [];
            this._values = [];
            this.size = 0;
        };
        Map.prototype.forEach = function (callback, thisArg) {
            for (var i = 0; i < this._keys.length; i++)
                callback.call(thisArg, this._values[i], this._keys[i], this);
        };
        g.Map = Map;
    }

    if (typeof g.Set === 'undefined') {
        var Set = function (items) {
            this._items = [];
            this.size = 0;
            if (items && typeof items.length === 'number') {
                for (var i = 0; i < items.length; i++) this.add(items[i]);
            }
        };
        Set.prototype.add = function (value) {
            if (indexOfKey(this._items, value) < 0) this._items.push(value);
            this.size = this._items.length;
            return this;
        };
        Set.prototype.has = function (value) {
            return indexOfKey(this._items, value) >= 0;
        };
        Set.prototype['delete'] = function (value) {
            var i = indexOfKey(this._items, value);
            if (i < 0) return false;
            this._items.splice(i, 1);
            this.size = this._items.length;
            return true;
        };
        Set.prototype.clear = function () {
            this._items = [];
            this.size = 0;
        };
        Set.prototype.forEach = function (callback, thisArg) {
            for (var i = 0; i < this._items.length; i++)
                callback.call(thisArg, this._items[i], this._items[i], this);
        };
        g.Set = Set;
    }

    /* Without weak references the collections fall back to their
     * strong counterparts: keys are compared with the same semantics,
     * only memory is not reclaimed early. */
    if (typeof g.WeakMap === 'undefined') g.WeakMap = g.Map;
    if (typeof g.WeakSet === 'undefined') g.WeakSet = g.Set;

    /* Other ES5/ES6 helpers that modern scripts commonly rely on. */
    if (typeof g.Object.assign === 'undefined') {
        g.Object.assign = function (target) {
            if (target === null || target === undefined)
                throw new TypeError('Cannot convert undefined or null to object');
            var to = Object(target);
            for (var i = 1; i < arguments.length; i++) {
                var src = arguments[i];
                if (src === null || src === undefined) continue;
                for (var key in src) {
                    if (Object.prototype.hasOwnProperty.call(src, key))
                        to[key] = src[key];
                }
            }
            return to;
        };
    }

    if (typeof g.Object.entries === 'undefined') {
        g.Object.entries = function (obj) {
            var out = [];
            for (var key in obj) {
                if (Object.prototype.hasOwnProperty.call(obj, key))
                    out.push([key, obj[key]]);
            }
            return out;
        };
    }

    if (typeof g.Object.values === 'undefined') {
        g.Object.values = function (obj) {
            var out = [];
            for (var key in obj) {
                if (Object.prototype.hasOwnProperty.call(obj, key))
                    out.push(obj[key]);
            }
            return out;
        };
    }

    if (typeof g.Array.from === 'undefined') {
        g.Array.from = function (items, mapFn, thisArg) {
            var out = [];
            if (items === null || items === undefined) return out;
            var len = items.length >>> 0;
            for (var i = 0; i < len; i++) {
                var value = items[i];
                out.push(mapFn ? mapFn.call(thisArg, value, i) : value);
            }
            return out;
        };
    }

    if (typeof g.Array.prototype.includes === 'undefined') {
        g.Array.prototype.includes = function (value, from) {
            var len = this.length >>> 0;
            var i = from === undefined ? 0 : (from | 0);
            if (i < 0) i = Math.max(0, len + i);
            for (; i < len; i++) {
                var item = this[i];
                if (item === value || (item !== item && value !== value))
                    return true;
            }
            return false;
        };
    }

    if (typeof g.Array.prototype.find === 'undefined') {
        g.Array.prototype.find = function (callback, thisArg) {
            for (var i = 0; i < this.length; i++) {
                if (callback.call(thisArg, this[i], i, this))
                    return this[i];
            }
            return undefined;
        };
    }

    if (typeof g.Array.prototype.findIndex === 'undefined') {
        g.Array.prototype.findIndex = function (callback, thisArg) {
            for (var i = 0; i < this.length; i++) {
                if (callback.call(thisArg, this[i], i, this))
                    return i;
            }
            return -1;
        };
    }

    if (typeof g.String.prototype.startsWith === 'undefined') {
        g.String.prototype.startsWith = function (search, pos) {
            pos = pos | 0;
            search = String(search);
            return String(this).substring(pos, pos + search.length) === search;
        };
    }

    if (typeof g.String.prototype.endsWith === 'undefined') {
        g.String.prototype.endsWith = function (search, pos) {
            var str = String(this);
            var needle = String(search);
            var end = pos === undefined ? str.length : Math.min(pos | 0, str.length);
            return str.substring(end - needle.length, end) === needle;
        };
    }

    if (typeof g.String.prototype.includes === 'undefined') {
        g.String.prototype.includes = function (search, pos) {
            return String(this).indexOf(String(search), pos | 0) !== -1;
        };
    }

    if (typeof g.String.prototype.repeat === 'undefined') {
        g.String.prototype.repeat = function (count) {
            var out = '';
            var str = String(this);
            count = count | 0;
            for (var i = 0; i < count; i++) out += str;
            return out;
        };
    }

    if (typeof g.Number.isNaN === 'undefined') {
        g.Number.isNaN = function (value) {
            return typeof value === 'number' && value !== value;
        };
    }

    if (typeof g.Number.isFinite === 'undefined') {
        g.Number.isFinite = function (value) {
            return typeof value === 'number' && isFinite(value);
        };
    }

    if (typeof g.Number.isInteger === 'undefined') {
        g.Number.isInteger = function (value) {
            return typeof value === 'number' && isFinite(value) &&
                    Math.floor(value) === value;
        };
    }

    if (typeof g.Math.trunc === 'undefined') {
        g.Math.trunc = function (value) {
            return value < 0 ? Math.ceil(value) : Math.floor(value);
        };
    }

    if (typeof g.Math.sign === 'undefined') {
        g.Math.sign = function (value) {
            value = +value;
            return (value > 0) - (value < 0) || value;
        };
    }
})();

/* Touch handler properties (element.ontouchstart = fn). */
(function () {
    var doc;
    try { doc = document; } catch (e) { return; }
    if (!doc) return;
    try {
        var proto = Object.getPrototypeOf(doc.createElement('div'));
        while (proto) {
            if (typeof proto.addEventListener === 'function') break;
            proto = Object.getPrototypeOf(proto);
        }
        if (!proto) return;
        var names = ['touchstart', 'touchmove', 'touchend', 'touchcancel'];
        for (var i = 0; i < names.length; i++) {
            (function (type) {
                var prop = 'on' + type;
                if (prop in proto) return;
                Object.defineProperty(proto, prop, {
                    get: function () { return this['__ns_' + prop] || null; },
                    set: function (fn) {
                        this['__ns_' + prop] = fn;
                        if (typeof fn === 'function')
                            this.addEventListener(type, fn, false);
                    },
                    configurable: true
                });
            })(names[i]);
        }
    } catch (e) {}
})();

/* window.event: legacy handlers read the latest event from a global.
 * addEventListener is wrapped so window.event is set while a listener
 * runs, layered on top of the touch wrappers above. */
(function () {
    var g = this;
    if (!g) return;
    if (typeof g.event !== 'undefined') return;
    g.event = null;

    var wrappers = [];

    function captureOf(opts) {
        return (typeof opts === 'object' && opts !== null) ? !!opts.capture : !!opts;
    }

    function findProto(obj) {
        var p = obj ? Object.getPrototypeOf(obj) : null;
        while (p) {
            if (typeof p.addEventListener === 'function') return p;
            p = Object.getPrototypeOf(p);
        }
        return null;
    }

    function install(proto) {
        if (!proto || typeof proto.addEventListener !== 'function') return;
        var add = proto.addEventListener;
        var rem = proto.removeEventListener;
        if (typeof rem !== 'function' || add.__nsEventShim) return;

        var shimAdd = function (type, listener, opts) {
            var capture = captureOf(opts);
            var once = (typeof opts === 'object' && opts !== null) ? !!opts.once : false;
            for (var i = 0; i < wrappers.length; i++) {
                var w = wrappers[i];
                if (w.target === this && w.type === type &&
                    w.listener === listener && w.capture === capture)
                    return;
            }
            var fn = listener;
            if (typeof fn !== 'function' && listener && listener.handleEvent)
                fn = function (ev) { return listener.handleEvent(ev); };
            if (typeof fn !== 'function')
                return add.call(this, type, listener, capture);
            var self = this;
            var wrapped = function (ev) {
                if (once) {
                    try { self.removeEventListener(type, listener, capture); } catch (e) {}
                }
                g.event = ev;
                return fn.call(this, ev);
            };
            wrappers.push({
                target: this, type: type, listener: listener,
                capture: capture, wrapped: wrapped, remove: rem
            });
            return add.call(this, type, wrapped, capture);
        };
        shimAdd.__nsEventShim = true;

        proto.addEventListener = shimAdd;
        proto.removeEventListener = function (type, listener, opts) {
            var capture = captureOf(opts);
            for (var i = 0; i < wrappers.length; i++) {
                var w = wrappers[i];
                if (w.target === this && w.type === type &&
                    w.listener === listener && w.capture === capture) {
                    wrappers.splice(i, 1);
                    return w.remove.call(this, type, w.wrapped, capture);
                }
            }
            return rem.call(this, type, listener, capture);
        };
    }

    try { install(findProto(document)); } catch (e) {}
    try { install(findProto(document.createElement('div'))); } catch (e) {}
    try { install(findProto(window)); } catch (e) {}
})();

/* Same-origin HTTP(S) GET via the browser fetcher. The native bridge
 * validates the destination against the document, never a script-supplied
 * origin. Unsupported request options fail before network access. */
(function (g) {
    var nativeRequest = g.__nsRequestText;
    if (typeof nativeRequest !== 'function') return;
    try { delete g.__nsRequestText; } catch (ignore) {}

    function request(url, options, state) {
        options = options || {};
        return new g.Promise(function (resolve, reject) {
            if (String(options.method || 'GET').toUpperCase() !== 'GET' ||
                options.body != null || options.headers && Object.keys(options.headers).length ||
                options.credentials === 'omit' || options.mode === 'no-cors' ||
                options.integrity || typeof url !== 'string') {
                reject(new TypeError('Only same-origin GET without custom headers is available'));
                return;
            }
            var signal = options.signal;
            if (signal && signal.aborted) { reject(signal.reason); return; }
            if (signal && (typeof signal.addEventListener !== 'function' ||
                typeof signal.removeEventListener !== 'function')) {
                reject(new TypeError('Expected an AbortSignal')); return;
            }
            var start = g.performance && g.performance.now ? g.performance.now() : 0;
            var id = nativeRequest(url), timer, complete = false;
            function abort() { stop(signal.reason); }
            function release() { if (signal) signal.removeEventListener('abort', abort); }
            if (!id) { reject(new TypeError('GET request unavailable')); return; }
            function stop(reason) {
                if (complete) return;
                complete = true;
                if (timer !== undefined) clearTimeout(timer);
                nativeRequest(id, true);
                release();
                reject(typeof reason === 'string' ? new Error(reason) : reason);
            }
            state.stop = stop;
            if (signal) signal.addEventListener('abort', abort);
            function poll() {
                if (complete) return;
                try {
                    var result = nativeRequest(id, false);
                    if (result === null) { timer = setTimeout(poll, 30); return; }
                    complete = true;
                    release();
                    if (!result || !result.status) {
                        reject(new TypeError('Network request failed'));
                        return;
                    }
                    if (g.__nsNetworkEntry) {
                        try {
                            var absolute = new g.URL(url, g.location.href).href;
                            g.__nsNetworkEntry(absolute, state.xhr ? 'xmlhttprequest' : 'fetch',
                                start, result.bytes.byteLength, result.status);
                        } catch (ignore) {}
                    }
                    resolve(result);
                } catch (e) { stop('Network request failed'); }
            }
            timer = setTimeout(poll, 0);
        });
    }

    function response(result) {
        var bytes = result.bytes;
        function consume(fn) {
            if (res.bodyUsed) return g.Promise.reject(new TypeError('Body consumed'));
            res.bodyUsed = true;
            return g.Promise.resolve().then(function () { return fn(bytes); });
        }
        function decode(data) { return new g.TextDecoder().decode(data); }
        var res = {
            headers: {
                get: function (key) { return result.headers[String(key).toLowerCase()] || null; },
                has: function (key) { return String(key).toLowerCase() in result.headers; },
                forEach: function (fn, obj) {
                    var headers = this;
                    Object.keys(result.headers).sort().forEach(function (name) {
                        fn.call(obj, result.headers[name], name, headers);
                    });
                }
            },
            status: result.status, ok: result.status >= 200 && result.status < 300,
            statusText: '', bodyUsed: false, redirected: false, type: 'basic',
            text: function () { return consume(decode); },
            json: function () { return consume(function (b) { return JSON.parse(decode(b)); }); },
            arrayBuffer: function () { return consume(function (b) { return b; }); },
            clone: function () {
                if (res.bodyUsed) throw new TypeError('Body consumed');
                return response({status: result.status, headers: result.headers, bytes: new Uint8Array(new Uint8Array(bytes)).buffer});
            }
        };
        return res;
    }
    g.fetch = function (url, options) {
        if (url && typeof url.href === 'string') url = url.href;
        return request(url, options, {}).then(response);
    };

    function fire(xhr, type) {
        var ev = {
            type: type, target: xhr, currentTarget: xhr,
            bubbles: false, cancelable: false,
            preventDefault: function () {},
            stopPropagation: function () {}
        };
        try { g.event = ev; } catch (e) {}
        var handler = xhr['on' + type];
        if (typeof handler === 'function') {
            try { handler.call(xhr, ev); } catch (ignored) {}
        }
        var list = xhr._listeners[type];
        if (list) {
            list = list.slice();
            for (var i = 0; i < list.length; i++) {
                try { list[i].call(xhr, ev); } catch (e) {}
            }
        }
    }

    function parseJson(text) {
        try { return JSON.parse(text); } catch (e) { return null; }
    }

    function finish(xhr, state, event) {
        if (xhr._pending !== state) return;
        xhr._pending = null;
        if (state.timer !== undefined) clearTimeout(state.timer);
        xhr.readyState = 4;
        fire(xhr, 'readystatechange');
        fire(xhr, event);
        fire(xhr, 'loadend');
    }

    function XMLHttpRequest() {
        this.readyState = 0;
        this.status = 0;
        this.statusText = '';
        this.responseText = '';
        this.response = '';
        this.responseType = '';
        this.responseXML = null;
        this.timeout = 0;
        this.withCredentials = false;
        this.onreadystatechange = null;
        this.onload = null;
        this.onerror = null;
        this.onabort = null;
        this.ontimeout = null;
        this.onprogress = null;
        this._method = 'GET';
        this._url = '';
        this._async = true;
        this._headers = Object.create(null);
        this._responseHeaders = Object.create(null);
        this._listeners = {};
        this._sent = false;
    }

    XMLHttpRequest.UNSENT = 0;
    XMLHttpRequest.OPENED = 1;
    XMLHttpRequest.HEADERS_RECEIVED = 2;
    XMLHttpRequest.LOADING = 3;
    XMLHttpRequest.DONE = 4;
    XMLHttpRequest.prototype.UNSENT = 0;
    XMLHttpRequest.prototype.OPENED = 1;
    XMLHttpRequest.prototype.HEADERS_RECEIVED = 2;
    XMLHttpRequest.prototype.LOADING = 3;
    XMLHttpRequest.prototype.DONE = 4;

    XMLHttpRequest.prototype.open = function (method, url, async, user, password) {
        if (this._pending) this.abort();
        this._method = String(method || 'GET').toUpperCase();
        this._url = String(url || '');
        this._async = async === undefined ? true : !!async;
        this._user = user;
        this._password = password;
        this._headers = Object.create(null);
        this._responseHeaders = Object.create(null);
        this._sent = false;
        this.status = 0;
        this.statusText = '';
        this.responseText = '';
        this.response = '';
        this.readyState = 1;
        fire(this, 'readystatechange');
    };

    XMLHttpRequest.prototype.setRequestHeader = function (name, value) {
        if (this.readyState !== 1 || this._sent) return;
        name = String(name).toLowerCase();
        this._headers[name] = Object.prototype.hasOwnProperty.call(this._headers, name)
            ? this._headers[name] + ', ' + String(value)
            : String(value);
    };

    XMLHttpRequest.prototype.send = function (body) {
        if (this.readyState !== 1 || this._sent) throw new Error('Invalid request state');
        if (!this._async || this._user != null || this._password != null)
            throw new Error('Synchronous or authenticated XHR is unavailable');
        if (['', 'text', 'json', 'arraybuffer'].indexOf(this.responseType) < 0)
            throw new Error('Unsupported XHR responseType');
        var xhr = this, state = {xhr:true};
        xhr._sent = true;
        xhr._pending = state;
        var task = request(xhr._url, {method: xhr._method, headers: xhr._headers}, state);
        if (xhr.timeout > 0) state.timer = setTimeout(function () {
            if (state.stop) state.stop('Timed out');
            finish(xhr, state, 'timeout');
        }, xhr.timeout);
        fire(xhr, 'loadstart');
        task.then(function (result) {
            if (xhr._pending !== state) return;
            xhr.status = result.status;
            xhr._responseHeaders = result.headers;
            xhr.readyState = 2;
            fire(xhr, 'readystatechange');
            if (xhr._pending !== state) return;
            xhr.readyState = 3;
            fire(xhr, 'readystatechange');
            if (xhr._pending !== state) return;
            if (xhr.responseType === 'arraybuffer') xhr.response = result.bytes;
            else {
                var text = new g.TextDecoder().decode(result.bytes);
                if (xhr.responseType === 'json') xhr.response = parseJson(text);
                else xhr.response = xhr.responseText = text;
            }
            fire(xhr, 'progress');
            finish(xhr, state, 'load');
        }).then(null, function () { finish(xhr, state, 'error'); });
    };

    XMLHttpRequest.prototype.abort = function () {
        var state = this._pending;
        this.status = 0;
        this.responseText = '';
        this.response = null;
        if (state) {
            if (state.stop) state.stop('Aborted');
            finish(this, state, 'abort');
        }
        this.readyState = 0;
        this._sent = false;
    };

    XMLHttpRequest.prototype.getResponseHeader = function (name) {
        return this.readyState < 2 ? null : this._responseHeaders[String(name).toLowerCase()] || null;
    };
    XMLHttpRequest.prototype.getAllResponseHeaders = function () {
        if (this.readyState < 2) return '';
        var h = this._responseHeaders;
        return Object.keys(h).sort().map(function (name) {
            return name + ': ' + h[name] + '\r\n';
        }).join('');
    };
    XMLHttpRequest.prototype.overrideMimeType = function () {};

    XMLHttpRequest.prototype.addEventListener = function (type, fn) {
        if (typeof fn !== 'function') return;
        if (!this._listeners[type]) this._listeners[type] = [];
        this._listeners[type].push(fn);
    };

    XMLHttpRequest.prototype.removeEventListener = function (type, fn) {
        var list = this._listeners[type];
        if (!list) return;
        for (var i = 0; i < list.length; i++) {
            if (list[i] === fn) { list.splice(i, 1); return; }
        }
    };

    XMLHttpRequest.prototype.dispatchEvent = function (ev) {
        if (ev && ev.type) fire(this, ev.type);
        return true;
    };

    g.XMLHttpRequest = XMLHttpRequest;
})(window);

/* MDN Web API standards compliance layer */
(function (g) {
    var doc;
    try { doc = g.document; } catch (e) { return; }
    if (!doc) return;

    /* 1. ES6+ String / Array / Object / Promise / Base64 / queueMicrotask */
    try {
        if (!String.prototype.padStart) {
            String.prototype.padStart = function (len, pad) {
                var s = String(this);
                len = len >> 0;
                if (s.length >= len) return s;
                pad = pad === undefined ? ' ' : String(pad);
                if (!pad) return s;
                var need = len - s.length;
                var out = '';
                while (out.length < need) out += pad;
                return out.slice(0, need) + s;
            };
        }
        if (!String.prototype.padEnd) {
            String.prototype.padEnd = function (len, pad) {
                var s = String(this);
                len = len >> 0;
                if (s.length >= len) return s;
                pad = pad === undefined ? ' ' : String(pad);
                if (!pad) return s;
                var need = len - s.length;
                var out = '';
                while (out.length < need) out += pad;
                return s + out.slice(0, need);
            };
        }
        if (!String.prototype.trimStart) {
            String.prototype.trimStart = function () { return String(this).replace(/^\s+/, ''); };
        }
        if (!String.prototype.trimEnd) {
            String.prototype.trimEnd = function () { return String(this).replace(/\s+$/, ''); };
        }
        if (!String.prototype.trimLeft) String.prototype.trimLeft = String.prototype.trimStart;
        if (!String.prototype.trimRight) String.prototype.trimRight = String.prototype.trimEnd;
        if (!String.prototype.replaceAll) {
            String.prototype.replaceAll = function (search, replacement) {
                var s = String(this);
                if (search instanceof RegExp) {
                    if (search.flags && search.flags.indexOf('g') < 0)
                        throw new TypeError('replaceAll requires global RegExp');
                    return s.replace(search, replacement);
                }
                return s.split(String(search)).join(String(replacement));
            };
        }
        if (!String.prototype.at) {
            String.prototype.at = function (n) {
                var s = String(this);
                n = Math.trunc(n) || 0;
                if (n < 0) n += s.length;
                return (n < 0 || n >= s.length) ? undefined : s.charAt(n);
            };
        }
        if (!Array.prototype.at) {
            Array.prototype.at = function (n) {
                n = Math.trunc(n) || 0;
                if (n < 0) n += this.length;
                return (n < 0 || n >= this.length) ? undefined : this[n];
            };
        }
        if (!Array.prototype.flat) {
            Array.prototype.flat = function (depth) {
                var d = depth === undefined ? 1 : Number(depth);
                var out = [];
                (function flatten(arr, cur) {
                    for (var i = 0; i < arr.length; i++) {
                        if (!(i in arr)) continue;
                        if (Array.isArray(arr[i]) && cur > 0) flatten(arr[i], cur - 1);
                        else out.push(arr[i]);
                    }
                })(this, d);
                return out;
            };
        }
        if (!Array.prototype.flatMap) {
            Array.prototype.flatMap = function (fn, thisArg) {
                return this.map(fn, thisArg).flat(1);
            };
        }
        if (!Array.prototype.findLast) {
            Array.prototype.findLast = function (fn, thisArg) {
                for (var i = this.length - 1; i >= 0; i--) {
                    if (fn.call(thisArg, this[i], i, this)) return this[i];
                }
                return undefined;
            };
        }
        if (!Array.prototype.findLastIndex) {
            Array.prototype.findLastIndex = function (fn, thisArg) {
                for (var i = this.length - 1; i >= 0; i--) {
                    if (fn.call(thisArg, this[i], i, this)) return i;
                }
                return -1;
            };
        }
        if (!Object.fromEntries) {
            Object.fromEntries = function (entries) {
                var o = {};
                if (!entries) return o;
                for (var i = 0; i < entries.length; i++) {
                    var pair = entries[i];
                    if (pair) o[pair[0]] = pair[1];
                }
                return o;
            };
        }
        if (!Object.hasOwn) {
            Object.hasOwn = function (obj, prop) {
                return Object.prototype.hasOwnProperty.call(obj, prop);
            };
        }
        if (typeof g.AggregateError === 'undefined') {
            g.AggregateError = function AggregateError(errors, message) {
                var e = new Error(message || '');
                e.name = 'AggregateError';
                e.errors = Array.isArray(errors) ? errors.slice() : [];
                return e;
            };
        }
        if (g.Promise && !g.Promise.any) {
            g.Promise.any = function (iterable) {
                return new g.Promise(function (resolve, reject) {
                    var list = Array.prototype.slice.call(iterable || []);
                    if (list.length === 0) {
                        reject(new g.AggregateError([], 'All promises were rejected'));
                        return;
                    }
                    var errors = new Array(list.length), rejected = 0;
                    list.forEach(function (item, idx) {
                        g.Promise.resolve(item).then(resolve, function (err) {
                            errors[idx] = err;
                            if (++rejected === list.length) {
                                reject(new g.AggregateError(errors, 'All promises were rejected'));
                            }
                        });
                    });
                });
            };
        }
        if (typeof g.queueMicrotask !== 'function') {
            g.queueMicrotask = function (cb) {
                if (typeof cb !== 'function') throw new TypeError('Callback must be a function');
                if (g.Promise) g.Promise.resolve().then(cb);
                else g.setTimeout(cb, 0);
            };
        }
    } catch (e) {}

    /* 2. Element.dataset & Element.insertAdjacentHTML (called from native C bindings) */
    try {
        var toAttr = function (prop) {
            return 'data-' + String(prop).replace(/[A-Z]/g, function (m) { return '-' + m.toLowerCase(); });
        };
        var toCamel = function (attr) {
            return String(attr).slice(5).replace(/-([a-z])/g, function (_, c) { return c.toUpperCase(); });
        };
        Object.defineProperty(g, '__nsGetDataset', {
            value: function (el) {
                if (!el) return undefined;
                if (el.__nsDataset) return el.__nsDataset;
                var ds = new Proxy({}, {
                    get: function (t, k) {
                        if (typeof k !== 'string') return undefined;
                        var v = el.getAttribute(toAttr(k));
                        return v === null ? undefined : v;
                    },
                    set: function (t, k, v) {
                        if (typeof k === 'string') el.setAttribute(toAttr(k), String(v));
                        return true;
                    },
                    has: function (t, k) {
                        return typeof k === 'string' && el.hasAttribute(toAttr(k));
                    },
                    deleteProperty: function (t, k) {
                        if (typeof k === 'string') el.removeAttribute(toAttr(k));
                        return true;
                    },
                    ownKeys: function () {
                        var keys = [], attrs = el.attributes;
                        if (attrs) {
                            for (var i = 0; i < attrs.length; i++) {
                                var n = attrs[i] && attrs[i].name;
                                if (n && n.indexOf('data-') === 0) keys.push(toCamel(n));
                            }
                        }
                        return keys;
                    },
                    getOwnPropertyDescriptor: function (t, k) {
                        if (typeof k === 'string' && el.hasAttribute(toAttr(k))) {
                            return { configurable: true, enumerable: true, writable: true, value: el.getAttribute(toAttr(k)) };
                        }
                        return undefined;
                    }
                });
                el.__nsDataset = ds;
                return ds;
            },
            configurable: true
        });
        Object.defineProperty(g, '__nsInsertAdjacentHTML', {
            value: function (el, position, html) {
                if (!el) return;
                var pos = String(position || '').toLowerCase();
                var tmp = doc.createElement('div');
                tmp.innerHTML = String(html);
                var nodes = [];
                while (tmp.firstChild) {
                    nodes.push(tmp.firstChild);
                    tmp.removeChild(tmp.firstChild);
                }
                var i, parent = el.parentNode;
                if (pos === 'beforebegin') {
                    if (!parent) return;
                    for (i = 0; i < nodes.length; i++) parent.insertBefore(nodes[i], el);
                } else if (pos === 'afterbegin') {
                    var first = el.firstChild;
                    for (i = 0; i < nodes.length; i++) el.insertBefore(nodes[i], first);
                } else if (pos === 'beforeend') {
                    for (i = 0; i < nodes.length; i++) el.appendChild(nodes[i]);
                } else if (pos === 'afterend') {
                    if (!parent) return;
                    var next = el.nextSibling;
                    for (i = 0; i < nodes.length; i++) parent.insertBefore(nodes[i], next);
                }
            },
            configurable: true
        });
        var nsHistory = null;
        Object.defineProperty(g, '__nsGetHistory', {
            value: function () {
                if (nsHistory) return nsHistory;
                var sr = 'auto';
                nsHistory = {
                    length: 1,
                    state: null,
                    back: function () {},
                    forward: function () {},
                    go: function () {},
                    pushState: function (state, title, url) { this.state = state; this.length++; },
                    replaceState: function (state, title, url) { this.state = state; }
                };
                Object.defineProperty(nsHistory, 'scrollRestoration', {
                    get: function () { return sr; },
                    set: function (v) { if (v === 'auto' || v === 'manual') sr = v; },
                    configurable: true
                });
                return nsHistory;
            },
            configurable: true
        });
    } catch (e) {}

    /* 3. DOMParser */
    try {
        function findByIdRec(node, id) {
            var c = node ? node.firstChild : null;
            while (c) {
                if (c.nodeType === 1) {
                    if (c.id === id || (c.getAttribute && c.getAttribute('id') === id)) return c;
                    var found = findByIdRec(c, id);
                    if (found) return found;
                }
                c = c.nextSibling;
            }
            return null;
        }
        g.DOMParser = function DOMParser() {};
        g.DOMParser.prototype.parseFromString = function (str, type) {
            var root = doc.createElement('div');
            root.innerHTML = String(str || '');
            return {
                documentElement: root,
                body: root,
                head: doc.createElement('head'),
                nodeType: 9,
                contentType: String(type || 'text/html'),
                getElementById: function (id) {
                    return findByIdRec(root, String(id));
                },
                querySelector: function (s) { return root.querySelector(s); },
                querySelectorAll: function (s) { return root.querySelectorAll(s); },
                getElementsByTagName: function (t) { return root.getElementsByTagName(t); },
                getElementsByClassName: function (c) { return root.getElementsByClassName(c); }
            };
        };
    } catch (e) {}

    /* 4. CustomEvent & MouseEvent constructors + layerX/layerY */
    try {
        g.CustomEvent = function CustomEvent(type, params) {
            params = params || {};
            var evt;
            try {
                evt = doc.createEvent('Event');
                evt.initEvent(String(type), !!params.bubbles, !!params.cancelable);
            } catch (err) {
                evt = { type: String(type), bubbles: !!params.bubbles, cancelable: !!params.cancelable,
                        preventDefault: function () {}, stopPropagation: function () {} };
            }
            evt.detail = params.detail !== undefined ? params.detail : null;
            evt.initCustomEvent = function (t, b, c, d) {
                if (this.initEvent) this.initEvent(String(t), !!b, !!c);
                this.detail = d !== undefined ? d : null;
            };
            return evt;
        };
        if (typeof g.MouseEvent !== 'undefined' && g.MouseEvent.prototype) {
            var mp = g.MouseEvent.prototype;
            if (!('layerX' in mp)) {
                Object.defineProperty(mp, 'layerX', {
                    get: function () { return typeof this.offsetX === 'number' ? this.offsetX : (this.clientX || 0); },
                    configurable: true
                });
            }
            if (!('layerY' in mp)) {
                Object.defineProperty(mp, 'layerY', {
                    get: function () { return typeof this.offsetY === 'number' ? this.offsetY : (this.clientY || 0); },
                    configurable: true
                });
            }
        }
        var NativeMouseEvent = g.MouseEvent;
        g.MouseEvent = function MouseEvent(type, params) {
            params = params || {};
            var evt;
            try {
                evt = doc.createEvent('Event');
                evt.initEvent(String(type), !!params.bubbles, !!params.cancelable);
            } catch (err) {
                evt = { type: String(type), bubbles: !!params.bubbles, cancelable: !!params.cancelable,
                        preventDefault: function () {}, stopPropagation: function () {} };
            }
            evt.clientX = Number(params.clientX || 0);
            evt.clientY = Number(params.clientY || 0);
            evt.screenX = Number(params.screenX || 0);
            evt.screenY = Number(params.screenY || 0);
            evt.pageX = evt.clientX;
            evt.pageY = evt.clientY;
            evt.offsetX = evt.clientX;
            evt.offsetY = evt.clientY;
            evt.layerX = evt.clientX;
            evt.layerY = evt.clientY;
            evt.button = Number(params.button || 0);
            evt.buttons = Number(params.buttons || 0);
            evt.ctrlKey = !!params.ctrlKey;
            evt.shiftKey = !!params.shiftKey;
            evt.altKey = !!params.altKey;
            evt.metaKey = !!params.metaKey;
            return evt;
        };
        if (NativeMouseEvent && NativeMouseEvent.prototype) {
            g.MouseEvent.prototype = NativeMouseEvent.prototype;
        }
    } catch (e) {}

    /* 5. Fetch API: Headers, Request, Response */
    try {
        if (typeof g.Headers !== 'function') {
            g.Headers = function Headers(init) {
                this._map = Object.create(null);
                if (init instanceof Headers) {
                    var self = this;
                    init.forEach(function (v, k) { self.append(k, v); });
                } else if (Array.isArray(init)) {
                    for (var i = 0; i < init.length; i++) this.append(init[i][0], init[i][1]);
                } else if (init && typeof init === 'object') {
                    var ks = Object.keys(init);
                    for (var j = 0; j < ks.length; j++) this.append(ks[j], init[ks[j]]);
                }
            };
            g.Headers.prototype.append = function (name, value) {
                var k = String(name).toLowerCase();
                this._map[k] = (k in this._map) ? (this._map[k] + ', ' + String(value)) : String(value);
            };
            g.Headers.prototype.set = function (name, value) {
                this._map[String(name).toLowerCase()] = String(value);
            };
            g.Headers.prototype.get = function (name) {
                var k = String(name).toLowerCase();
                return (k in this._map) ? this._map[k] : null;
            };
            g.Headers.prototype.has = function (name) {
                return String(name).toLowerCase() in this._map;
            };
            g.Headers.prototype.delete = function (name) {
                delete this._map[String(name).toLowerCase()];
            };
            g.Headers.prototype.forEach = function (fn, thisArg) {
                var ks = Object.keys(this._map).sort();
                for (var i = 0; i < ks.length; i++) fn.call(thisArg, this._map[ks[i]], ks[i], this);
            };
            g.Headers.prototype.keys = function () { return Object.keys(this._map).sort(); };
            g.Headers.prototype.values = function () {
                var self = this;
                return Object.keys(this._map).sort().map(function (k) { return self._map[k]; });
            };
            g.Headers.prototype.entries = function () {
                var self = this;
                return Object.keys(this._map).sort().map(function (k) { return [k, self._map[k]]; });
            };
        }
        if (typeof g.Request !== 'function') {
            g.Request = function Request(input, init) {
                init = init || {};
                this.url = (input && typeof input === 'object' && input.url) ? input.url : String(input || '');
                this.method = String(init.method || (input && input.method) || 'GET').toUpperCase();
                this.headers = new g.Headers(init.headers || (input && input.headers));
                this.body = init.body !== undefined ? init.body : null;
                this.mode = init.mode || 'cors';
                this.credentials = init.credentials || 'same-origin';
                this.cache = init.cache || 'default';
                this.redirect = init.redirect || 'follow';
                this.signal = init.signal || null;
            };
            g.Request.prototype.clone = function () {
                return new g.Request(this.url, {
                    method: this.method, headers: this.headers, body: this.body,
                    mode: this.mode, credentials: this.credentials, cache: this.cache,
                    redirect: this.redirect, signal: this.signal
                });
            };
        }
        if (typeof g.Response !== 'function') {
            g.Response = function Response(body, init) {
                init = init || {};
                this._body = body !== undefined && body !== null ? String(body) : '';
                this.status = init.status !== undefined ? Number(init.status) : 200;
                this.statusText = init.statusText !== undefined ? String(init.statusText) : '';
                this.ok = this.status >= 200 && this.status < 300;
                this.headers = new g.Headers(init.headers);
                this.type = 'default';
                this.url = '';
                this.redirected = false;
                this.bodyUsed = false;
            };
            g.Response.prototype.text = function () {
                this.bodyUsed = true;
                return g.Promise.resolve(this._body);
            };
            g.Response.prototype.json = function () {
                this.bodyUsed = true;
                try { return g.Promise.resolve(JSON.parse(this._body)); }
                catch (e) { return g.Promise.reject(e); }
            };
            g.Response.prototype.arrayBuffer = function () {
                this.bodyUsed = true;
                var enc = new g.TextEncoder().encode(this._body);
                return g.Promise.resolve(enc.buffer);
            };
            g.Response.prototype.clone = function () {
                return new g.Response(this._body, {
                    status: this.status, statusText: this.statusText, headers: this.headers
                });
            };
            g.Response.json = function (data, init) {
                init = init || {};
                var h = new g.Headers(init.headers);
                if (!h.has('content-type')) h.set('content-type', 'application/json');
                return new g.Response(JSON.stringify(data), { status: init.status || 200, statusText: init.statusText || '', headers: h });
            };
        }
    } catch (e) {}

    /* 6. BroadcastChannel */
    try {
        var bcChannels = Object.create(null);
        g.BroadcastChannel = function BroadcastChannel(name) {
            this.name = String(name);
            this.onmessage = null;
            this.onmessageerror = null;
            this._closed = false;
            this._listeners = Object.create(null);
            if (!bcChannels[this.name]) bcChannels[this.name] = [];
            bcChannels[this.name].push(this);
        };
        g.BroadcastChannel.prototype.postMessage = function (data) {
            if (this._closed) throw new Error('BroadcastChannel is closed');
            var peers = (bcChannels[this.name] || []).slice();
            for (var i = 0; i < peers.length; i++) {
                var peer = peers[i];
                if (peer === this || peer._closed) continue;
                var ev = { type: 'message', data: data, origin: (g.location && g.location.origin) || '', target: peer };
                if (typeof peer.onmessage === 'function') {
                    try { peer.onmessage.call(peer, ev); } catch (e) {}
                }
                var ls = peer._listeners.message;
                if (ls) {
                    ls = ls.slice();
                    for (var j = 0; j < ls.length; j++) {
                        try { ls[j].call(peer, ev); } catch (e) {}
                    }
                }
            }
        };
        g.BroadcastChannel.prototype.close = function () {
            this._closed = true;
            var list = bcChannels[this.name];
            if (list) {
                var idx = list.indexOf(this);
                if (idx >= 0) list.splice(idx, 1);
            }
        };
        g.BroadcastChannel.prototype.addEventListener = function (type, fn) {
            if (typeof fn !== 'function') return;
            if (!this._listeners[type]) this._listeners[type] = [];
            if (this._listeners[type].indexOf(fn) < 0) this._listeners[type].push(fn);
        };
        g.BroadcastChannel.prototype.removeEventListener = function (type, fn) {
            var list = this._listeners[type];
            if (!list) return;
            var idx = list.indexOf(fn);
            if (idx >= 0) list.splice(idx, 1);
        };
    } catch (e) {}

    /* 7. Web Crypto API (getRandomValues, randomUUID) */
    try {
        if (typeof g.crypto !== 'object' || !g.crypto) g.crypto = {};
        if (typeof g.crypto.getRandomValues !== 'function') {
            g.crypto.getRandomValues = function (arr) {
                if (!arr || typeof arr.length !== 'number') throw new TypeError('Expected TypedArray');
                var bytes = new Uint8Array(arr.buffer, arr.byteOffset, arr.byteLength);
                for (var i = 0; i < bytes.length; i++) {
                    bytes[i] = (Math.random() * 256) | 0;
                }
                return arr;
            };
        }
        if (typeof g.crypto.randomUUID !== 'function') {
            g.crypto.randomUUID = function () {
                var b = new Uint8Array(16);
                g.crypto.getRandomValues(b);
                b[6] = (b[6] & 0x0f) | 0x40;
                b[8] = (b[8] & 0x3f) | 0x80;
                var hex = '';
                for (var i = 0; i < 16; i++) {
                    var h = b[i].toString(16);
                    if (h.length < 2) h = '0' + h;
                    hex += h;
                    if (i === 3 || i === 5 || i === 7 || i === 9) hex += '-';
                }
                return hex;
            };
        }
    } catch (e) {}

    /* 8. Performance.navigation, History.scrollRestoration, Navigator APIs, Document APIs */
    try {
        if (g.performance && typeof g.performance.navigation === 'undefined') {
            g.performance.navigation = {
                TYPE_NAVIGATE: 0, TYPE_RELOAD: 1, TYPE_BACK_FORWARD: 2, TYPE_RESERVED: 255,
                type: 0, redirectCount: 0
            };
        }
        if (g.history && typeof g.history.scrollRestoration === 'undefined') {
            var sr = 'auto';
            Object.defineProperty(g.history, 'scrollRestoration', {
                get: function () { return sr; },
                set: function (v) { if (v === 'auto' || v === 'manual') sr = v; },
                configurable: true
            });
        }
        if (g.navigator) {
            if (!g.navigator.permissions) {
                g.navigator.permissions = {
                    query: function (desc) {
                        var name = (desc && desc.name) ? String(desc.name) : '';
                        return g.Promise.resolve({
                            name: name, state: 'prompt', onchange: null,
                            addEventListener: function () {}, removeEventListener: function () {}
                        });
                    }
                };
            }
            if (!g.navigator.userActivation) {
                var uaState = { isActive: false, hasBeenActive: false };
                var markActive = function () { uaState.isActive = true; uaState.hasBeenActive = true; };
                try {
                    g.addEventListener('mousedown', markActive, true);
                    g.addEventListener('keydown', markActive, true);
                    g.addEventListener('click', markActive, true);
                } catch (ignore) {}
                g.navigator.userActivation = uaState;
            }
            if (typeof g.navigator.globalPrivacyControl === 'undefined') {
                g.navigator.globalPrivacyControl = false;
            }
            if (typeof g.navigator.getBattery !== 'function') {
                g.navigator.getBattery = function () {
                    return g.Promise.resolve({
                        charging: true, chargingTime: 0, dischargingTime: Infinity, level: 1.0,
                        onchargingchange: null, onchargingtimechange: null,
                        ondischargingtimechange: null, onlevelchange: null,
                        addEventListener: function () {}, removeEventListener: function () {}
                    });
                };
            }
        }
        if (typeof doc.elementsFromPoint !== 'function') {
            doc.elementsFromPoint = function (x, y) {
                var out = [];
                var el = typeof doc.elementFromPoint === 'function' ? doc.elementFromPoint(x, y) : null;
                while (el && el.nodeType === 1) {
                    out.push(el);
                    el = el.parentElement;
                }
                return out;
            };
        }
        if (typeof doc.pictureInPictureEnabled === 'undefined') {
            doc.pictureInPictureEnabled = false;
        }
        /* HTMLMediaElement.canPlayType */
        var canPlay = function (type) {
            var t = String(type || '').toLowerCase();
            if (t.indexOf('video/mp4') === 0 || t.indexOf('audio/mpeg') === 0 || t.indexOf('audio/mp3') === 0)
                return 'maybe';
            return '';
        };
        var vp = Object.getPrototypeOf(doc.createElement('video'));
        var ap = Object.getPrototypeOf(doc.createElement('audio'));
        if (vp && typeof vp.canPlayType !== 'function') {
            Object.defineProperty(vp, 'canPlayType', { value: canPlay, writable: true, configurable: true });
        }
        if (ap && ap !== vp && typeof ap.canPlayType !== 'function') {
            Object.defineProperty(ap, 'canPlayType', { value: canPlay, writable: true, configurable: true });
        }
    } catch (e) {}
})(window);
