
/*
 * Compatibility shims for the classic, DOM-heavy games on froxot.de.
 * Duktape itself handles their ES5 syntax; these fill the browser API
 * gaps in NetSurf's DOM bindings.
 */
(function () {
    var doc;
    try { doc = document; } catch (e) { return; }
    if (!doc) return;

    var styleSheet = null;
    var styleSeq = 0;
    var styled = [];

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

    function kebab(name) {
        return String(name).replace(/[A-Z]/g, function (m) {
            return '-' + m.toLowerCase();
        });
    }

    function syncStyles() {
        if (!styleSheet) {
            var parent = doc.head || doc.documentElement;
            if (!parent) return;
            try {
                styleSheet = doc.createElement('style');
                styleSheet.setAttribute('type', 'text/css');
                styleSheet.id = '__ns_js_style';
                parent.appendChild(styleSheet);
            } catch (e) {
                styleSheet = null;
                return;
            }
        }
        var css = '';
        for (var i = 0; i < styled.length; i++) {
            var item = styled[i];
            var el = item.el;
            var body = '';
            for (var key in item.values) {
                if (Object.prototype.hasOwnProperty.call(item.values, key)) {
                    body += key + ':' + item.values[key] + ' !important;';
                }
            }
            if (!body) continue;
            if (!el.id) el.id = '__nsjs' + (++styleSeq);
            css += '#' + el.id + '{' + body + '}\n';
        }
        try {
            styleSheet.textContent = css;
        } catch (e) {
            try { styleSheet.innerHTML = css; } catch (e2) {}
        }
    }

    function getStyle(el) {
        if (el.__nsStyleObj) return el.__nsStyleObj;
        var values = {};
        var obj = {
            setProperty: function (name, value) {
                if (value === null || value === undefined || value === '') {
                    delete values[name];
                } else {
                    values[name] = String(value);
                }
                syncStyles();
            },
            removeProperty: function (name) {
                delete values[name];
                syncStyles();
                return '';
            },
            getPropertyValue: function (name) {
                return values[name] || '';
            },
            get cssText() {
                var s = '';
                for (var k in values) {
                    if (Object.prototype.hasOwnProperty.call(values, k))
                        s += k + ':' + values[k] + ';';
                }
                return s;
            },
            set cssText(v) {
                values = {};
                var parts = String(v || '').split(';');
                for (var i = 0; i < parts.length; i++) {
                    var p = parts[i].split(':');
                    if (p.length >= 2)
                        values[String(p[0]).replace(/^\s+|\s+$/g, '')] =
                            String(p.slice(1).join(':')).replace(/^\s+|\s+$/g, '');
                }
                syncStyles();
            },
            item: function (i) {
                var n = 0;
                for (var k in values) {
                    if (Object.prototype.hasOwnProperty.call(values, k)) {
                        if (n === i) return k;
                        n++;
                    }
                }
                return '';
            }
        };

        var props = ['visibility', 'display', 'backgroundColor', 'color',
            'width', 'height', 'left', 'top', 'right', 'bottom', 'position',
            'fontSize', 'fontWeight', 'fontFamily', 'textAlign', 'opacity',
            'margin', 'padding', 'border', 'overflow', 'zIndex', 'cursor',
            'background', 'textDecoration', 'lineHeight'];
        for (var pi = 0; pi < props.length; pi++) {
            (function (prop) {
                try {
                    Object.defineProperty(obj, prop, {
                        get: function () { return values[kebab(prop)] || ''; },
                        set: function (v) {
                            if (v === null || v === undefined || v === '')
                                delete values[kebab(prop)];
                            else
                                values[kebab(prop)] = String(v);
                            syncStyles();
                        }
                    });
                } catch (e) {}
            })(props[pi]);
        }

        styled.push({ el: el, values: values });
        try { el.__nsStyleObj = obj; } catch (e) {}
        return obj;
    }

    /* Replace the stub style getter with a backed style object. */
    try {
        var testEl = doc.createElement('div');
        var proto = Object.getPrototypeOf(testEl);
        while (proto) {
            var desc = Object.getOwnPropertyDescriptor(proto, 'style');
            if (desc && desc.get) {
                Object.defineProperty(proto, 'style', {
                    get: function () { return getStyle(this); },
                    configurable: true
                });
                break;
            }
            proto = Object.getPrototypeOf(proto);
        }
    } catch (e) {}

    /* Simple selector engine covering the forms used by froxot games. */
    function matches(el, selector) {
        selector = selector.replace(/^\s+|\s+$/g, '');
        if (!selector) return false;
        var checked = selector.indexOf(':checked') >= 0;
        selector = selector.replace(':checked', '');
        var id = null, cls = null, tag = null;
        var hash = selector.indexOf('#');
        if (hash >= 0) {
            id = selector.substring(hash + 1);
            selector = selector.substring(0, hash);
        }
        var dot = selector.indexOf('.');
        if (dot >= 0) {
            cls = selector.substring(dot + 1);
            selector = selector.substring(0, dot);
        }
        tag = selector;
        if (checked && !el.checked) return false;
        if (id && el.id !== id) return false;
        if (cls) {
            var names = String(el.className || '').split(/\s+/);
            var found = false;
            for (var i = 0; i < names.length; i++)
                if (names[i] === cls) found = true;
            if (!found) return false;
        }
        if (tag && tag !== '*' &&
            String(el.nodeName).toLowerCase() !== tag.toLowerCase())
            return false;
        return true;
    }

    function queryAll(root, selector) {
        var parts = String(selector).split(',');
        var result = [];
        var all = eachElement(root, '*', []);
        for (var p = 0; p < parts.length; p++) {
            for (var i = 0; i < all.length; i++) {
                if (matches(all[i], parts[p])) {
                    if (result.indexOf(all[i]) < 0) result.push(all[i]);
                }
            }
        }
        return result;
    }

    function queryOne(root, selector) {
        var all = queryAll(root, selector);
        return all.length ? all[0] : null;
    }

    try { doc.querySelector = function (s) { return queryOne(doc, s); }; } catch (e) {}
    try { doc.querySelectorAll = function (s) { return makeCollection(queryAll(doc, s)); }; } catch (e) {}

    function elementProto() {
        try {
            var el = doc.createElement('div');
            var p = Object.getPrototypeOf(el);
            while (p) {
                if (typeof p.getElementsByTagName === 'function') return p;
                p = Object.getPrototypeOf(p);
            }
        } catch (e) {}
        return null;
    }

    var eproto = elementProto();
    if (eproto) {
        try {
            eproto.querySelector = function (s) { return queryOne(this, s); };
            eproto.querySelectorAll = function (s) {
                return makeCollection(queryAll(this, s));
            };
            eproto.getElementsByTagName = function (tag) {
                return makeCollection(eachElement(this, tag, []));
            };
            eproto.getElementsByClassName = function (cls) {
                var all = eachElement(this, '*', []);
                var out = [];
                for (var i = 0; i < all.length; i++) {
                    var names = String(all[i].className || '').split(/\s+/);
                    for (var n = 0; n < names.length; n++)
                        if (names[n] === cls) out.push(all[i]);
                }
                return makeCollection(out);
            };
        } catch (e) {}
    }

    try {
        doc.getElementsByTagName = function (tag) {
            return makeCollection(eachElement(doc, tag, []));
        };
        doc.getElementsByClassName = function (cls) {
            var all = eachElement(doc, '*', []);
            var out = [];
            for (var i = 0; i < all.length; i++) {
                var names = String(all[i].className || '').split(/\s+/);
                for (var n = 0; n < names.length; n++)
                    if (names[n] === cls) out.push(all[i]);
            }
            return makeCollection(out);
        };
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

    /* Legacy Image() constructor used for sprite preloading. */
    try {
        if (typeof window.Image === 'undefined') {
            window.Image = function (w, h) {
                var img = doc.createElement('img');
                if (w) img.width = w;
                if (h) img.height = h;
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

    /* Minimal localStorage so score-saving code does not throw. */
    try {
        if (typeof window.localStorage === 'undefined') {
            var store = {};
            window.localStorage = {
                getItem: function (k) { return Object.prototype.hasOwnProperty.call(store, k) ? store[k] : null; },
                setItem: function (k, v) { store[k] = String(v); },
                removeItem: function (k) { delete store[k]; },
                clear: function () { store = {}; },
                key: function (i) { var n = 0; for (var k in store) { if (n === i) return k; n++; } return null; }
            };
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
        var all = eachElement(doc, '*', []);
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
    setTimeout(installNamed, 200);
    setTimeout(installNamed, 1200);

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
            evProto.addEventListener = function (type, listener, opts) {
                if (touchMap[type]) {
                    var wrapped = wrapTouch(listener, type);
                    touchWrappers.push({ target: this, type: type, listener: listener, wrapped: wrapped });
                    return add.call(this, touchMap[type], wrapped, opts);
                }
                return add.call(this, type, listener, opts);
            };
            evProto.removeEventListener = function (type, listener, opts) {
                if (touchMap[type]) {
                    for (var i = 0; i < touchWrappers.length; i++) {
                        var w = touchWrappers[i];
                        if (w.target === this && w.type === type && w.listener === listener) {
                            touchWrappers.splice(i, 1);
                            return rem.call(this, touchMap[type], w.wrapped, opts);
                        }
                    }
                    return;
                }
                return rem.call(this, type, listener, opts);
            };
        }
    } catch (e) {}

    /* Approximate box metrics from element attributes/styles. */
    function sizeOf(el, name, fallback) {
        var v = null;
        try { v = el.getAttribute(name); } catch (e) {}
        if (!v) {
            try { v = el.style && el.style[name]; } catch (e) {}
        }
        var n = parseInt(v, 10);
        return isFinite(n) && n > 0 ? n : fallback;
    }

    function elementWidth(el) {
        var tag = el.nodeName ? String(el.nodeName).toLowerCase() : '';
        return sizeOf(el, 'width', tag === 'canvas' ? 300 : 320);
    }

    function elementHeight(el) {
        var tag = el.nodeName ? String(el.nodeName).toLowerCase() : '';
        return sizeOf(el, 'height', tag === 'canvas' ? 150 : 240);
    }

    try {
        var elProto = findEventProto(doc.createElement('div'));
        if (elProto) {
            elProto.getBoundingClientRect = function () {
                var w = elementWidth(this), h = elementHeight(this);
                return { left: 0, top: 0, right: w, bottom: h,
                         width: w, height: h, x: 0, y: 0 };
            };
            Object.defineProperty(elProto, 'offsetWidth', {
                get: function () { return elementWidth(this); },
                configurable: true
            });
            Object.defineProperty(elProto, 'offsetHeight', {
                get: function () { return elementHeight(this); },
                configurable: true
            });
            Object.defineProperty(elProto, 'clientWidth', {
                get: function () { return elementWidth(this); },
                configurable: true
            });
            Object.defineProperty(elProto, 'clientHeight', {
                get: function () { return elementHeight(this); },
                configurable: true
            });
            Object.defineProperty(elProto, 'offsetLeft', { get: function () { return 0; }, configurable: true });
            Object.defineProperty(elProto, 'offsetTop', { get: function () { return 0; }, configurable: true });
            Object.defineProperty(elProto, 'scrollWidth', { get: function () { return elementWidth(this); }, configurable: true });
            Object.defineProperty(elProto, 'scrollHeight', { get: function () { return elementHeight(this); }, configurable: true });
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

/* Third pass: form child names, children collection, mouse coordinates. */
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
        var forms = eachElement(doc, []);
        for (var f = 0; f < forms.length; f++) {
            var form = forms[f];
            if (!form.nodeName || String(form.nodeName).toLowerCase() !== 'form')
                continue;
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
    }

    setTimeout(installFormNames, 250);
    setTimeout(installFormNames, 1300);

    try {
        var test = doc.createElement('div');
        var proto = Object.getPrototypeOf(test);
        while (proto) {
            if (typeof proto.addEventListener === 'function') break;
            proto = Object.getPrototypeOf(proto);
        }
        if (proto) {
            if (!('children' in proto)) {
                Object.defineProperty(proto, 'children', {
                    get: function () {
                        var out = [];
                        var child = this.firstChild;
                        while (child) {
                            if (child.nodeType === 1) out.push(child);
                            child = child.nextSibling;
                        }
                        return collection(out);
                    },
                    configurable: true
                });
            }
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
                    get: function () { return this.clientX || 0; },
                    configurable: true
                });
            }
            if (!('offsetY' in mp)) {
                Object.defineProperty(mp, 'offsetY', {
                    get: function () { return this.clientY || 0; },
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

    try {
        doc.elementFromPoint = function () { return doc.body; };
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
                availWidth: 320, availHeight: 240, colorDepth: 24, pixelDepth: 24 };
        }
        if (typeof window.orientation === 'undefined')
            window.orientation = 0;
    } catch (e) {}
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
