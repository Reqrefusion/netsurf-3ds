/* Additional ES5-compatible APIs for the Duktape frontend. */
;(function (g) {
    'use strict';
    function define(obj, name, descriptor) {
        descriptor.configurable = true;
        try { Object.defineProperty(obj, name, descriptor); }
        catch (e) { /* A native non-configurable binding takes priority. */ }
    }
    function provide(obj, name, fn) {
        if (!(name in obj)) define(obj, name, {value: fn, writable: true});
    }
    var slice = Array.prototype.slice;
    provide(Object, 'fromEntries', function (pairs) {
        var result = {};
        Array.from(pairs).forEach(function (pair) {
            if (Object(pair) !== pair) throw new TypeError('Expected entry');
            Object.defineProperty(result, pair[0], {
                value: pair[1], enumerable: true, configurable: true, writable: true
            });
        });
        return result;
    });
    provide(Object, 'hasOwn', function (obj, name) {
        return Object.prototype.hasOwnProperty.call(obj, name);
    });
    provide(Array, 'of', function () { return slice.call(arguments); });
    function at(i) {
        i = Math.trunc(Number(i) || 0);
        if (i < 0) i += this.length;
        if (i >= 0 && i < this.length) return this[i];
    }
    provide(Math, 'trunc', function (n) { return n < 0 ? Math.ceil(n) : Math.floor(n); });
    provide(Array.prototype, 'at', at);
    provide(String.prototype, 'at', at);
    provide(Array.prototype, 'flat', function (depth) {
        depth = depth === undefined ? 1 : Math.trunc(Number(depth));
        var result = [];
        function append(arr, d) {
            Array.prototype.forEach.call(arr, function (v) {
                if (d > 0 && Array.isArray(v)) append(v, d - 1);
                else result.push(v);
            });
        }
        append(this, depth);
        return result;
    });
    provide(Array.prototype, 'flatMap', function (fn, receiver) {
        return Array.prototype.map.call(this, fn, receiver).flat();
    });
    ['padStart', 'padEnd'].forEach(function (name) {
        provide(String.prototype, name, function (length, fill) {
            var s = String(this), n = Math.floor(length) - s.length;
            if (!(n > 0)) return s;
            fill = fill === undefined ? ' ' : String(fill);
            if (!fill) return s;
            var pad = fill.repeat(Math.ceil(n / fill.length)).slice(0, n);
            return name === 'padStart' ? pad + s : s + pad;
        });
    });
    provide(String.prototype, 'trimStart', function () { return String(this).replace(/^\s+/, ''); });
    provide(String.prototype, 'trimEnd', function () { return String(this).replace(/\s+$/, ''); });
    if (g.Promise) {
        provide(g.Promise, 'allSettled', function (values) {
            var P = this;
            return new P(function (resolve, reject) {
                P.all(Array.from(values).map(function (v) {
                    return P.resolve(v).then(
                        function (x) { return {status: 'fulfilled', value: x}; },
                        function (x) { return {status: 'rejected', reason: x}; });
                })).then(resolve, reject);
            });
        });
        provide(g.Promise, 'any', function (values) {
            var P = this;
            return new P(function (resolve, reject) {
                var list = Array.from(values || []);
                if (!list.length) {
                    var emptyErr = typeof g.AggregateError === 'function'
                        ? new g.AggregateError([], 'All promises were rejected')
                        : new Error('All promises were rejected');
                    reject(emptyErr);
                    return;
                }
                var errors = new Array(list.length), rejected = 0;
                list.forEach(function (v, idx) {
                    P.resolve(v).then(resolve, function (err) {
                        errors[idx] = err;
                        if (++rejected === list.length) {
                            var agg = typeof g.AggregateError === 'function'
                                ? new g.AggregateError(errors, 'All promises were rejected')
                                : new Error('All promises were rejected');
                            reject(agg);
                        }
                    });
                });
            });
        });
    }

    /* Duktape stores UTF-16 code units internally. Encode scalar values
     * explicitly, including replacement of unpaired surrogates. */
    if (g.Uint8Array && g.ArrayBuffer) {
        function Encoder() {}
        define(Encoder.prototype, 'encoding', {get: function () { return 'utf-8'; }});
        Encoder.prototype.encodeInto = function (s, out) {
            s = String(s);
            var i = 0, j = 0;
            while (i < s.length) {
                var c = s.charCodeAt(i), next = s.charCodeAt(i + 1), count = 1;
                if (c >= 0xd800 && c <= 0xdbff && next >= 0xdc00 && next <= 0xdfff) {
                    c = 0x10000 + (c - 0xd800) * 1024 + next - 0xdc00;
                    count = 2;
                } else if (c >= 0xd800 && c <= 0xdfff) c = 0xfffd;
                var bytes = c < 128 ? 1 : c < 2048 ? 2 : c < 65536 ? 3 : 4;
                if (j + bytes > out.length) break;
                i += count;
                if (bytes === 1) out[j++] = c;
                else {
                    out[j++] = (bytes === 2 ? 192 : bytes === 3 ? 224 : 240) |
                        (c >> (6 * (bytes - 1)));
                    for (var k = bytes - 2; k >= 0; k--) out[j++] = 128 | ((c >> (6 * k)) & 63);
                }
            }
            return {read: i, written: j};
        };
        Encoder.prototype.encode = function (input) {
            var s = input === undefined ? '' : String(input);
            var buf = new Uint8Array(3 * s.length);
            var len = this.encodeInto(s, buf).written;
            return new Uint8Array(buf.subarray(0, len));
        };
        function Decoder(label, options) {
            if (label !== undefined && !/^(utf-?8|unicode-1-1-utf-8)$/i.test(String(label).trim()))
                throw new RangeError('Only UTF-8 decoding is available');
            this.encoding = 'utf-8';
            this.fatal = !!(options && options.fatal);
            this.ignoreBOM = !!(options && options.ignoreBOM);
            this._pending = [];
            this._started = false;
        }
        Decoder.prototype.decode = function (input, options) {
            var bytes = input === undefined ? new Uint8Array(0) :
                input instanceof ArrayBuffer ? new Uint8Array(input) :
                new Uint8Array(input.buffer, input.byteOffset, input.byteLength);
            var self = this, stream = !!(options && options.stream);
            var prev = this._pending, i = -prev.length, chunk = [], parts = [];
            this._pending = [];
            function byte(n) { return n < 0 ? prev[n + prev.length] : bytes[n]; }
            function emit(cp) {
                if (!self._started) {
                    self._started = true;
                    if (!self.ignoreBOM && cp === 0xfeff) return;
                }
                if (cp > 65535) {
                    cp -= 65536;
                    chunk.push(0xd800 + (cp >> 10), 0xdc00 + (cp & 1023));
                } else chunk.push(cp);
                if (chunk.length >= 256) {
                    parts.push(String.fromCharCode.apply(null, chunk));
                    chunk = [];
                }
            }
            function invalid() {
                if (self.fatal) { self._started = false; throw new TypeError('Invalid UTF-8'); }
                emit(0xfffd);
            }
            while (i < bytes.length) {
                var start = i, b = byte(i++);
                if (b < 128) { emit(b); continue; }
                if (b < 194 || b > 244) { invalid(); continue; }
                var n = b < 224 ? 1 : b < 240 ? 2 : 3, cp = b & (63 >> n);
                var lo = b === 224 ? 160 : b === 240 ? 144 : 128;
                var hi = b === 237 ? 159 : b === 244 ? 143 : 191;
                while (n && i < bytes.length && byte(i) >= lo && byte(i) <= hi) {
                    cp = (cp << 6) | (byte(i++) & 63);
                    lo = 128; hi = 191; n--;
                }
                if (!n) emit(cp);
                else if (stream && i === bytes.length) {
                    while (start < i) this._pending.push(byte(start++));
                } else invalid();
            }
            if (!stream) this._started = false;
            parts.push(String.fromCharCode.apply(null, chunk));
            return parts.join('');
        };
        provide(g, 'TextEncoder', Encoder);
        provide(g, 'TextDecoder', Decoder);
    }

    var doc = g.document;
    if (!doc || !doc.createElement) return;
    var element = Object.getPrototypeOf(doc.createElement('div'));
    while (element && !Object.prototype.hasOwnProperty.call(element, 'getAttribute'))
        element = Object.getPrototypeOf(element);
    if (!element) return;

    function method(name, fn) {
        define(element, name, {value: fn, writable: true});
    }
    function reflect(name, attr) {
        define(element, name, {
            get: function () { return this.hasAttribute(attr); },
            set: function (on) {
                if (on) this.setAttribute(attr, '');
                else this.removeAttribute(attr);
            }
        });
    }
    reflect('hidden', 'hidden');
    reflect('open', 'open');
    function reflectText(proto, keys) {
        keys.split(' ').forEach(function (name) {
            if (!proto || name in proto) return;
            var attr = name.toLowerCase();
            define(proto, name, {
                get: function () { return this.getAttribute(attr) || ''; },
                set: function (v) { this.setAttribute(attr, String(v)); }
            });
        });
    }
    reflectText(element, 'accessKey inputMode enterKeyHint slot role');
    var reflected = {
        input: 'placeholder pattern min max step accept autocomplete formTarget',
        textarea: 'placeholder autocomplete wrap',
        button: 'formTarget formMethod',
        img: 'alt srcset sizes loading decoding referrerPolicy',
        a: 'download ping hreflang referrerPolicy target rel',
        link: 'as media hreflang referrerPolicy rel',
        form: 'autocomplete target',
        script: 'integrity referrerPolicy',
        iframe: 'loading referrerPolicy name'
    };
    Object.keys(reflected).forEach(function (tag) {
        var proto = Object.getPrototypeOf(doc.createElement(tag));
        if (proto && proto !== element && proto !== Object.getPrototypeOf(doc.createElement('span')))
            reflectText(proto, reflected[tag]);
    });
    method('toggleAttribute', function (name, force) {
        var old = this.hasAttribute(name);
        var next = arguments.length < 2 ? !old : !!force;
        if (next && !old) this.setAttribute(name, '');
        if (!next && old) this.removeAttribute(name);
        return next;
    });
    method('getAttributeNames', function () {
        var names = [], attrs = this.attributes;
        for (var i = 0; i < attrs.length; i++) {
            var a = attrs.item(i);
            if (a) names.push(a.name || a.nodeName);
        }
        return names;
    });
    if (typeof Proxy === 'function') {
        define(element, 'dataset', {get: function () {
            var owner = this;
            function attr(key) {
                return 'data-' + key.replace(/[A-Z]/g, function (c) { return '-' + c.toLowerCase(); });
            }
            if (!owner.__nsDataset) define(owner, '__nsDataset', {value: new Proxy(Object.create(null), {
                get: function (_, k) {
                    if (typeof k === 'string' && owner.hasAttribute(attr(k))) return owner.getAttribute(attr(k));
                },
                set: function (_, k, v) {
                    if (typeof k !== 'string' || /-[a-z]/.test(k)) throw new TypeError('Invalid data key');
                    owner.setAttribute(attr(k), String(v));
                    return true;
                },
                has: function (_, k) { return typeof k === 'string' && owner.hasAttribute(attr(k)); },
                deleteProperty: function (_, k) { owner.removeAttribute(attr(k)); return true; },
                ownKeys: function () {
                    return owner.getAttributeNames().filter(function (k) {
                        return k.indexOf('data-') === 0;
                    }).map(function (k) {
                        return k.slice(5).replace(/-([a-z])/g, function (_, c) { return c.toUpperCase(); });
                    });
                }
            })});
            return owner.__nsDataset;
        }});
    }
    /* Direct children only. A nested table has its own row collection. */
    define(g, '__nsTableEdit', {value: function (parent, index, inserting) {
        var tag = String(parent.nodeName).toLowerCase();
        var nodes = [], heads = [], feet = [], lastBody;
        function rows(section, out) {
            for (var row = section.firstElementChild; row; row = row.nextElementSibling)
                if (/^tr$/i.test(row.nodeName)) out.push(row);
        }
        if (tag === 'table') {
            for (var child = parent.firstElementChild; child; child = child.nextElementSibling) {
                switch (String(child.nodeName).toLowerCase()) {
                case 'thead': rows(child, heads); break;
                case 'tfoot': rows(child, feet); break;
                case 'tbody': rows(child, nodes); lastBody = child; break;
                case 'tr': nodes.push(child); break;
                }
            }
            nodes = heads.concat(nodes, feet);
        } else if (tag === 'tr') {
            for (var cell = parent.firstElementChild; cell; cell = cell.nextElementSibling)
                if (/^(td|th)$/i.test(cell.nodeName)) nodes.push(cell);
        } else rows(parent, nodes);
        if (index < -1 || index > nodes.length || (!inserting && index === nodes.length))
            throw new RangeError('IndexSizeError');
        if (!inserting) {
            if (index === -1) index = nodes.length - 1;
            if (index >= 0) nodes[index].parentNode.removeChild(nodes[index]);
            return;
        }
        var entry = doc.createElement(tag === 'tr' ? 'td' : 'tr');
        if (index >= 0 && index < nodes.length) nodes[index].parentNode.insertBefore(entry, nodes[index]);
        else if (nodes.length) nodes[nodes.length - 1].parentNode.appendChild(entry);
        else if (tag === 'table') {
            if (!lastBody) lastBody = parent.appendChild(doc.createElement('tbody'));
            lastBody.appendChild(entry);
        } else parent.appendChild(entry);
        return entry;
    }});

    function asNode(v) {
        return v && typeof v.nodeType === 'number' ? v : doc.createTextNode(String(v));
    }
    function insert(parent, ref, values) {
        for (var i = 0; i < values.length; i++) {
            var node = asNode(values[i]);
            if (node === ref) continue;
            if (ref) parent.insertBefore(node, ref);
            else parent.appendChild(node);
        }
    }
    method('replaceChildren', function () {
        while (this.firstChild) this.removeChild(this.firstChild);
        insert(this, null, arguments);
    });
    method('before', function () {
        if (this.parentNode) insert(this.parentNode, this, arguments);
    });
    method('after', function () {
        if (this.parentNode) insert(this.parentNode, this.nextSibling, arguments);
    });
    method('replaceWith', function () {
        var parent = this.parentNode;
        if (!parent) return;
        insert(parent, this, arguments);
        if (slice.call(arguments).indexOf(this) < 0) parent.removeChild(this);
    });
    function adjacent(el, where, node) {
        switch (String(where).toLowerCase()) {
        case 'beforebegin': if (!el.parentNode) return null; insert(el.parentNode, el, [node]); break;
        case 'afterend': if (!el.parentNode) return null; insert(el.parentNode, el.nextSibling, [node]); break;
        case 'afterbegin': insert(el, el.firstChild, [node]); break;
        case 'beforeend': el.appendChild(node); break;
        default: throw new SyntaxError('Invalid insertion position');
        }
        return node;
    }
    method('insertAdjacentElement', function (where, el) {
        if (!el || el.nodeType !== 1) throw new TypeError('Expected element');
        return adjacent(this, where, el);
    });
    method('insertAdjacentText', function (where, text) {
        adjacent(this, where, doc.createTextNode(String(text)));
    });
    method('insertAdjacentHTML', function (where, markup) {
        var holder = doc.createElement('div');
        holder.innerHTML = String(markup);
        var position = String(where).toLowerCase();
        var reverse = position === 'afterbegin' || position === 'afterend';
        while (holder.firstChild) {
            var child = reverse ? holder.lastChild : holder.firstChild;
            holder.removeChild(child);
            if (!adjacent(this, where, child)) break;
        }
    });
    provide(g, 'Option', function (text, value, defaultSelected, selected) {
        var option = doc.createElement('option');
        option.textContent = text === undefined ? '' : String(text);
        if (value !== undefined) option.setAttribute('value', String(value));
        if (defaultSelected) option.setAttribute('selected', '');
        option.selected = !!selected;
        return option;
    });
    /* The first summary child controls its own disclosure widget. */
    doc.addEventListener('click', function (event) {
        if (event.defaultPrevented) return;
        var n = event.target;
        while (n && n.nodeType === 1 && !/^summary$/i.test(n.nodeName)) {
            if (/^(a|button|input|select|textarea)$/i.test(n.nodeName)) return;
            n = n.parentElement;
        }
        if (!n || !n.parentElement || !/^details$/i.test(n.parentElement.nodeName)) return;
        var details = n.parentElement;
        var child = details.firstElementChild;
        while (child && !/^summary$/i.test(child.nodeName)) child = child.nextElementSibling;
        if (child === n) details.toggleAttribute('open');
    }, false);
})(window);
/* Task scheduling and layout observers for the single-threaded frontend. */
;(function (g) {
    'use strict';
    var epoch = Date.now(), last = 0;
    function now() { last = Math.max(last, Date.now() - epoch); return last; }
    Object.defineProperty(g, '__nsFrameCallback', {value: function (callback) {
        return function () { callback.call(g, now()); };
    }});
    if (!g.performance) g.performance = { timeOrigin: epoch, now: now };
    try { if (g.performance && !g.performance.timing) {
        var timeline = [], perf = g.performance;
        var timing = {navigationStart:epoch, domLoading:epoch, domInteractive:0,
            domContentLoadedEventStart:0,domContentLoadedEventEnd:0,
            domComplete:0, loadEventStart:0, loadEventEnd:0};
        perf.timing = timing;
        if (typeof g.__nsHeapUsage === 'function') {
            Object.defineProperty(perf, 'memory', {get:g.__nsHeapUsage});
            delete g.__nsHeapUsage;
        }
        Object.defineProperty(g, '__nsNetworkEntry', {value:function (url, initiator, start, bytes, status) {
            var e = entry('resource', url, start, Math.max(0, now()-start));
            e.initiatorType = initiator;
            e.responseEnd = e.startTime + e.duration;
            e.decodedBodySize = bytes;
            e.responseStatus = status;
            /* Direct fetch_start requests bypass the document resource cache. */
            e.deliveryType = '';
        }});
        perf.clearResourceTimings = function () { clear('resource'); };
        g.document.addEventListener('readystatechange', function () {
            if (g.document.readyState === 'interactive') timing.domInteractive = Date.now();
            if (g.document.readyState === 'complete') timing.domComplete = Date.now();
        });
        g.document.addEventListener('DOMContentLoaded', function () {
            timing.domContentLoadedEventStart = Date.now();
            g.setTimeout(function () { timing.domContentLoadedEventEnd = Date.now(); }, 0);
        });
        g.addEventListener('load', function () {
            timing.loadEventStart = Date.now();
            g.setTimeout(function () { timing.loadEventEnd = Date.now(); }, 0);
        });
        function entry(type, name, start, duration) {
            var e = {name:String(name), entryType:type, startTime:start, duration:duration};
            timeline.push(e);
            if (timeline.length > 512) timeline.shift();
            return e;
        }
        function stamp(name, fallback) {
            if (name === undefined) return fallback;
            if (typeof name === 'number') return name;
            for (var i = timeline.length - 1; i >= 0; i--)
                if (timeline[i].entryType === 'mark' && timeline[i].name === name) return timeline[i].startTime;
            if (timing[name]) return timing[name] - epoch;
            throw new SyntaxError('Unknown performance mark');
        }
        perf.mark = function (name, opts) {
            return entry('mark',name,opts && opts.startTime !== undefined ? Number(opts.startTime) : now(),0);
        };
        perf.measure = function (name, start, end) {
            if (start && typeof start === 'object') { end = start.end; start = start.start; }
            var a = stamp(start,0), b = stamp(end,now());
            return entry('measure',name,a,b-a);
        };
        perf.getEntries = function () { return timeline.slice().sort(function (a,b) { return a.startTime-b.startTime; }); };
        perf.getEntriesByType = function (type) {
            return perf.getEntries().filter(function (e) { return e.entryType === type; });
        };
        perf.getEntriesByName = function (name,type) {
            return perf.getEntries().filter(function (e) { return e.name === name && (!type || e.entryType === type); });
        };
        function clear(type,name) {
            timeline = timeline.filter(function (e) { return e.entryType !== type || name !== undefined && e.name !== name; });
        }
        perf.clearMarks = function (name) { clear('mark',name); };
        perf.clearMeasures = function (name) { clear('measure',name); };
    } } catch (ignore) {}
    if (!g.requestIdleCallback) {
        g.requestIdleCallback = function (callback, options) {
            if (typeof callback !== 'function') throw new TypeError('Expected callback');
            var start = now(), timeout = options && Number(options.timeout);
            return g.setTimeout(function () {
                var deadline = now() + 8;
                callback({ didTimeout: timeout > 0 && now() - start >= timeout,
                    timeRemaining: function () { return Math.max(0, deadline - now()); } });
            }, timeout > 0 ? Math.min(16, timeout) : 16);
        };
        g.cancelIdleCallback = function (id) { g.clearTimeout(id); };
    }

    function rect(x, y, w, h) {
        return {x:x, y:y, top:y, left:x, width:w, height:h, right:x+w, bottom:y+h};
    }
    function viewport(observer) {
        var r = observer.root && observer.root.nodeType === 1 ?
            observer.root.getBoundingClientRect() : rect(0, 0, g.innerWidth, g.innerHeight);
        var m = observer.rootMargin.split(' ').map(function (v) {
            return parseFloat(v) * (v.slice(-1) === '%' ? r.width / 100 : 1);
        });
        return rect(r.left - m[3], r.top - m[0], r.width + m[1] + m[3], r.height + m[0] + m[2]);
    }
    function intersection(obs, item, bounds) {
        var target = item.target, r = target.getBoundingClientRect();
        var left = Math.max(r.left, bounds.left), top = Math.max(r.top, bounds.top);
        var right = Math.min(r.right, bounds.right), bottom = Math.min(r.bottom, bounds.bottom);
        var hit = right >= left && bottom >= top && (r.width > 0 || r.height > 0) &&
            (!obs.root || obs.root.contains(target));
        var area = r.width * r.height;
        var ratio = !hit ? 0 : area ? (right - left) * (bottom - top) / area : 1;
        var bucket = 0;
        while (bucket < obs.thresholds.length && ratio >= obs.thresholds[bucket]) bucket++;
        if (item.hit === hit && item.bucket === bucket) return;
        item.hit = hit;
        item.bucket = bucket;
        return {target:target, time:now(), rootBounds:bounds, boundingClientRect:r,
            intersectionRect:hit ? rect(left, top, right-left, bottom-top) : rect(0,0,0,0),
            isIntersecting:hit, intersectionRatio:ratio};
    }
    function resize(item) {
        var el = item.target, r = el.getBoundingClientRect();
        var w = el.clientWidth, h = el.clientHeight;
        var signature = item.border ? r.width + '/' + r.height : w + '/' + h;
        if (item.signature === signature) return;
        item.signature = signature;
        var style = g.getComputedStyle(el);
        function pad(k) { return parseFloat(style[k]) || 0; }
        var x = pad('paddingLeft'), y = pad('paddingTop');
        w = Math.max(0, w - x - pad('paddingRight'));
        h = Math.max(0, h - y - pad('paddingBottom'));
        return {target:el, contentRect:rect(x,y,w,h),
            borderBoxSize:[{inlineSize:r.width,blockSize:r.height}],
            contentBoxSize:[{inlineSize:w,blockSize:h}]};
    }
    var active = [], timer = null;
    function schedule() {
        if (timer === null && active.length) timer = g.setTimeout(tick, 80);
    }
    function tick() {
        timer = null;
        active.slice().forEach(function (obs) {
            try {
                var bounds = obs._resize ? null : viewport(obs);
                obs._items.forEach(function (item) {
                    var entry = obs._resize ? resize(item) : intersection(obs, item, bounds);
                    if (entry) obs._queue.push(entry);
                });
                if (obs._queue.length) obs._callback.call(obs, obs._queue.splice(0), obs);
            } catch (e) { if (g.console && g.console.error) g.console.error(String(e)); }
        });
        schedule();
    }
    function base(obs, callback, resizeMode) {
        if (typeof callback !== 'function') throw new TypeError('Expected callback');
        obs._callback = callback;
        obs._items = [];
        obs._queue = [];
        obs._resize = resizeMode;
    }
    function IntersectionObserver(callback, options) {
        base(this, callback, false);
        options = options || {};
        this.root = options.root || null;
        var m = String(options.rootMargin || '0px').trim().split(/\s+/);
        if (m.length > 4 || m.some(function (v) { return !/^[+-]?(?:\d+\.?\d*|\.\d+)(?:%|px)$/.test(v); }))
            throw new SyntaxError('Expected px or % margins');
        this.rootMargin = [m[0],m[1]||m[0],m[2]||m[0],m[3]||m[1]||m[0]].join(' ');
        var thresholds = options.threshold === undefined ? [0] : [].concat(options.threshold);
        this.thresholds = (thresholds.length ? thresholds : [0]).map(function (v) {
            v = Number(v);
            if (!(v >= 0 && v <= 1)) throw new RangeError('Invalid threshold');
            return v;
        }).sort(function (a,b) { return a-b; });
    }
    function ResizeObserver(callback) { base(this, callback, true); }
    [IntersectionObserver, ResizeObserver].forEach(function (Ctor) {
        Ctor.prototype.observe = function (target, opts) {
            if (!target || target.nodeType !== 1) throw new TypeError('Expected an element');
            if (this._items.some(function (entry) { return entry.target === target; })) return;
            this._items.push({target:target, border:opts && opts.box === 'border-box'});
            if (active.indexOf(this) < 0) active.push(this);
            schedule();
        };
        Ctor.prototype.disconnect = function () {
            var i = active.indexOf(this);
            if (i >= 0) active.splice(i,1);
            this._items.length = this._queue.length = 0;
            if (!active.length && timer !== null) { g.clearTimeout(timer); timer = null; }
        };
        Ctor.prototype.unobserve = function (target) {
            this._items = this._items.filter(function (entry) { return entry.target !== target; });
            if (!this._items.length) this.disconnect();
        };
    });
    IntersectionObserver.prototype.takeRecords = function () { return this._queue.splice(0); };
    if (!g.IntersectionObserver) g.IntersectionObserver = IntersectionObserver;
    if (!g.ResizeObserver) g.ResizeObserver = ResizeObserver;

    function AbortSignal() { this.aborted = false; this._handlers = []; }
    AbortSignal.prototype.addEventListener = function (type, fn) {
        if (type === 'abort' && fn && !this.aborted && this._handlers.indexOf(fn) < 0)
            this._handlers.push(fn);
    };
    AbortSignal.prototype.removeEventListener = function (type, fn) {
        var i = this._handlers.indexOf(fn);
        if (type === 'abort' && i >= 0) this._handlers.splice(i, 1);
    };
    AbortSignal.prototype.throwIfAborted = function () { if (this.aborted) throw this.reason; };
    function AbortController() { this.signal = new AbortSignal(); }
    AbortController.prototype.abort = function (reason) {
        var sig = this.signal;
        if (sig.aborted) return;
        sig.aborted = true;
        if (reason === undefined) { reason = new Error('Aborted'); reason.name = 'AbortError'; }
        sig.reason = reason;
        var ev = {type:'abort', target:sig, currentTarget:sig};
        var listeners = sig._handlers.splice(0);
        if (sig.onabort) listeners.push(sig.onabort);
        listeners.forEach(function (fn) {
            try {
                if (typeof fn === 'function') fn.call(sig, ev);
                else fn.handleEvent(ev);
            } catch (ignored) {}
        });
    };
    AbortSignal.abort = function (reason) {
        var ctl = new AbortController(); ctl.abort(reason); return ctl.signal;
    };
    AbortSignal.timeout = function (ms) {
        var ctl = new AbortController();
        g.setTimeout(function () {
            var reason = new Error('Timed out'); reason.name = 'TimeoutError'; ctl.abort(reason);
        }, ms);
        return ctl.signal;
    };
    if (!g.AbortController) { g.AbortController = AbortController; g.AbortSignal = AbortSignal; }
})(window);

/* Same-window asynchronous messages and in-process message channels. */
;(function (g) {
    'use strict';
    var deliver = g.__nsDeliverMessage;
    try { delete g.__nsDeliverMessage; } catch (ignore) {}
    function copy(value, seen, copies) {
        if (typeof value === 'function' || typeof value === 'symbol') throw new TypeError('DataCloneError');
        if (value === null || typeof value !== 'object') return value;
        var pos = seen.indexOf(value);
        if (pos >= 0) return copies[pos];
        var result;
        if (Array.isArray(value)) result = new Array(value.length);
        else if (value instanceof Date) result = new Date(value.getTime());
        else if (value instanceof RegExp) result = new RegExp(value.source, value.flags);
        else if (value instanceof ArrayBuffer) result = new Uint8Array(new Uint8Array(value)).buffer;
        else if (value.buffer instanceof ArrayBuffer && typeof value.BYTES_PER_ELEMENT === 'number')
            result = new value.constructor(value);
        else if (Object.getPrototypeOf(value) === Object.prototype || Object.getPrototypeOf(value) === null)
            result = {};
        else throw new TypeError('DataCloneError');
        seen.push(value); copies.push(result);
        if (Array.isArray(value) || Object.getPrototypeOf(result) === Object.prototype)
            Object.keys(value).forEach(function (key) {
                Object.defineProperty(result, key, {value: copy(value[key], seen, copies),
                    configurable:true, writable:true, enumerable:true});
            });
        return result;
    }
    function clone(value, options) {
        if (options && options.transfer && options.transfer.length) throw new TypeError('Transfer unsupported');
        return copy(value, [], []);
    }
    if (!g.structuredClone) g.structuredClone = clone;
    function message(data, target, origin, source) {
        return {type:'message', data:data, origin:origin, source:source, ports:[],
            target:target, currentTarget:target, bubbles:false, cancelable:false};
    }
    Object.defineProperty(g, '__nsPostMessage', {value:function (value, destination, transfer) {
        if (destination && typeof destination === 'object') {
            transfer = destination.transfer;
            destination = destination.targetOrigin;
        }
        var origin = String(g.location.origin);
        if (destination !== undefined && destination !== '/' && destination !== '*' &&
            destination !== origin) return;
        var data = clone(value, {transfer:transfer});
        g.setTimeout(function () {
            if (origin === String(g.location.origin)) deliver(message(data, g, origin, g));
        }, 0);
    }});

    function Port() {
        this._queue = [];
        this._listeners = [];
        this._running = this._pending = this._closed = false;
    }
    function pump(p) {
        if (!p._running || p._closed || p._pending || !p._queue.length) return;
        p._pending = true;
        g.setTimeout(function () {
            p._pending = false;
            if (p._closed || !p._queue.length) return;
            var e = message(p._queue.shift(), p, '', null);
            var listeners = p._listeners.slice();
            if (p._handler) listeners.push(p._handler);
            try {
                listeners.forEach(function (fn) {
                    if (typeof fn === 'function') fn.call(p,e);
                    else if (fn && fn.handleEvent) fn.handleEvent(e);
                });
            } finally { pump(p); }
        }, 0);
    }
    Port.prototype.start = function () { this._running = true; pump(this); };
    Port.prototype.close = function () {
        this._closed = true; this._queue.length = 0;
        if (this._peer) this._peer._peer = null;
        this._peer = null;
    };
    Port.prototype.postMessage = function (value, transfer) {
        var data = clone(value, {transfer:transfer});
        if (this._peer) { this._peer._queue.push(data); pump(this._peer); }
    };
    Port.prototype.addEventListener = function (type, fn) {
        if (type === 'message' && this._listeners.indexOf(fn) < 0) this._listeners.push(fn);
    };
    Port.prototype.removeEventListener = function (type, fn) {
        var index = this._listeners.indexOf(fn);
        if (type === 'message' && index >= 0) this._listeners.splice(index,1);
    };
    Object.defineProperty(Port.prototype, 'onmessage', {
        get:function () { return this._handler || null; },
        set:function (fn) { this._handler = fn; if (fn) this.start(); }
    });
    function MessageChannel() {
        this.port1 = new Port(); this.port2 = new Port();
        this.port1._peer = this.port2; this.port2._peer = this.port1;
    }
    try {
        Object.defineProperty(g, 'MessageChannel', {value:MessageChannel, configurable:true, writable:true});
        Object.defineProperty(g, 'MessagePort', {value:Port, configurable:true, writable:true});
    } catch (ignore) {}
})(window);

/* Numeric Web Animations subset. A single frame request drives all
 * running effects in this document. Detached elements can still be animated. */
;(function (g) {
    'use strict';
    var doc = g.document, proto = Object.getPrototypeOf(doc.createElement('div'));
    while (proto && !Object.prototype.hasOwnProperty.call(proto,'getAttribute'))
        proto = Object.getPrototypeOf(proto);
    if (!proto) return;
    function expose(obj, key, value) {
        try { Object.defineProperty(obj,key,{value:value, writable:true, configurable:true}); }
        catch (ignore) {}
    }
    expose(proto, 'getClientRects', function () {
        var box = this.getBoundingClientRect();
        var list = this.isConnected && (box.width || box.height) ? [box] : [];
        list.item = function (index) { return this[index] || null; };
        return list;
    });
    var active = [], scheduled = false;
    function schedule() {
        if (scheduled || !active.some(function (a) { return a.playState === 'running'; })) return;
        scheduled = true;
        g.requestAnimationFrame(function (stamp) {
            scheduled = false;
            active.slice().forEach(function (a) {
                if (a.playState !== 'running') return;
                try { a._tick(stamp); } catch (err) { a.cancel(); }
            });
            schedule();
        });
    }
    function names(name) { return name.replace(/[A-Z]/g, function (c) { return '-' + c.toLowerCase(); }); }
    function tracks(input, element) {
        var all = Object.create(null), computed = g.getComputedStyle(element);
        function push(name, value, offset) {
            if (/^(offset|easing|composite)$/.test(name)) return;
            var key = names(name);
            if (!all[key]) all[key] = [];
            all[key].push({offset:offset, value:String(value)});
        }
        if (Array.isArray(input)) {
            input.forEach(function (frame,i) {
                var offset = frame.offset == null ? (input.length === 1 ? 1 : i/(input.length-1)) : Number(frame.offset);
                Object.keys(frame).forEach(function (key) { push(key,frame[key],offset); });
            });
        } else {
            Object.keys(input || {}).forEach(function (key) {
                var values = [].concat(input[key]);
                values.forEach(function (v,i) { push(key,v,values.length===1 ? 1 : i/(values.length-1)); });
            });
        }
        Object.keys(all).forEach(function (key) {
            var list = all[key], base = computed.getPropertyValue(key);
            if (list[0].offset > 0) list.unshift({offset:0,value:base});
            if (list[list.length-1].offset < 1) list.push({offset:1,value:base});
            list.forEach(function (f,i) {
                if (!(f.offset >= 0 && f.offset <= 1) || i && f.offset < list[i-1].offset)
                    throw new TypeError('Invalid keyframe offsets');
            });
        });
        return all;
    }
    function interpolate(list, t) {
        var i = 1;
        while (i < list.length && list[i].offset < t) i++;
        if (i >= list.length) return list[list.length - 1].value;
        var a = list[i-1], b = list[i], span = b.offset - a.offset;
        var f = span ? (t-a.offset)/span : 1;
        if (f <= 0) return a.value;
        if (f >= 1) return b.value;
        var re = /-?(?:\d*\.?\d+)(?:e[+-]?\d+)?/gi;
        var dest = b.value.match(re), index = 0;
        if (!dest || a.value.replace(re,'#') !== b.value.replace(re,'#') ||
            /[#'"]|url\(/i.test(a.value)) return f < 0.5 ? a.value : b.value;
        return a.value.replace(re,function (v) {
            var n = Number(v);
            return String(Math.round((n+(Number(dest[index++])-n)*f)*10000)/10000);
        });
    }
    function remove(a) {
        var index = active.indexOf(a);
        if (index >= 0) active.splice(index,1);
    }
    function Animation(el, frames, options) {
        var self = this;
        this._target = el;
        this._tracks = tracks(frames,el);
        this._opts = typeof options === 'number' ? {duration:options} : options || {};
        this._length = Number(this._opts.duration || 0);
        this._iterations = this._opts.iterations === undefined ? 1 : Number(this._opts.iterations);
        if (!(this._length >= 0 && isFinite(this._length) && this._iterations >= 0))
            throw new TypeError('Invalid animation timing');
        this._original = Object.create(null);
        Object.keys(this._tracks).forEach(function (key) {
            self._original[key] = [el.style.getPropertyValue(key), el.style.getPropertyPriority(key)];
        });
        this.playbackRate = 1;
        this.currentTime = 0;
        this.id = String(this._opts.id || '');
        this.playState = 'idle';
        this.play();
    }
    Animation.prototype._restore = function () {
        var self = this;
        Object.keys(this._original).forEach(function (key) {
            var pair = self._original[key];
            self._target.style.setProperty(key,pair[0],pair[1]);
        });
    };
    Animation.prototype._draw = function (time, end) {
        var o = this._opts, n = this._length ? time/this._length : 1;
        var cycle = Math.floor(n), f = n - cycle;
        if (end && f === 0 && n > 0) { f = 1; cycle--; }
        if (o.direction === 'reverse' || o.direction === 'alternate' && cycle%2 ||
            o.direction === 'alternate-reverse' && !(cycle%2)) f=1-f;
        if (o.easing && o.easing.indexOf('ease') === 0) f = f*f*(3-2*f);
        var self = this;
        Object.keys(this._tracks).forEach(function (key) {
            self._target.style.setProperty(key,interpolate(self._tracks[key],f));
        });
    };
    Animation.prototype._tick = function (stamp) {
        if (this._last != null) this.currentTime += (stamp - this._last)*this.playbackRate;
        this._last = stamp;
        var time = this.currentTime - Number(this._opts.delay || 0);
        if (time < 0 && this.playbackRate >= 0) {
            if (/^(both|backwards)$/.test(this._opts.fill)) this._draw(0,false);
            return;
        }
        if (this.playbackRate < 0 ? time <= 0 : time >= this._length*this._iterations)
            this.finish();
        else this._draw(time,false);
    };
    Animation.prototype.play = function () {
        if (this.playState === 'running') return;
        if (this.playState !== 'paused') {
            var self = this;
            this.finished = new g.Promise(function (resolve,reject) { self._resolve = resolve; self._reject = reject; });
            this.currentTime = this.playbackRate < 0 ? this._length*this._iterations : 0;
        }
        if (active.indexOf(this) < 0) active.push(this);
        this._last = null;
        this.playState = 'running';
        schedule();
    };
    Animation.prototype.pause = function () { if (this.playState === 'running') this.playState = 'paused'; };
    Animation.prototype.reverse = function () { this.playbackRate *= -1; this.play(); };
    Animation.prototype.cancel = function () {
        if (this.playState === 'idle') return;
        remove(this);
        this._restore();
        this.playState = 'idle';
        this.currentTime = null;
        var e = new Error('Animation canceled'); e.name = 'AbortError';
        this._reject(e);
        if (this.oncancel) this.oncancel({target:this,type:'cancel'});
    };
    Animation.prototype.finish = function () {
        var time = this.playbackRate < 0 ? 0 : this._length*this._iterations;
        if (!isFinite(time)) throw new Error('Cannot finish an infinite animation');
        remove(this);
        this.playState = 'finished';
        this.currentTime = time + Number(this._opts.delay || 0);
        if (/^(forwards|both)$/.test(this._opts.fill)) this._draw(time,true);
        else this._restore();
        this._resolve(this);
        if (this.onfinish) this.onfinish({target:this,type:'finish'});
    };
    expose(proto,'animate',function (frames,options) { return new Animation(this,frames,options); });
    expose(proto,'getAnimations',function (opts) {
        var root = this;
        return active.filter(function (a) { return a._target === root || opts && opts.subtree && root.contains(a._target); });
    });
    expose(doc,'getAnimations',function () { return active.filter(function (a) { return a._target.isConnected; }); });
})(window);

/* Resolve URLs with NetSurf's parser, including document-relative paths. */
;(function (g) {
    'use strict';
    var resolve = g.__nsResolveURL;
    if (typeof resolve !== 'function') return;
    try { delete g.__nsResolveURL; } catch (ignore) {}
    var scheme = /^[a-z][a-z0-9+.-]*:/i;
    function setURL(obj, value, base) {
        value = String(value).trim();
        if (base !== undefined) base = String(base).trim();
        if (base === undefined ? !scheme.test(value) : !scheme.test(base))
            throw new TypeError('Invalid URL');
        var href = resolve(value, base);
        var m = href && /^([^:]+:)(?:\/\/([^\/?#]*))?([^?#]*)(\?[^#]*)?(#.*)?$/.exec(href);
        if (!m) throw new TypeError('Invalid URL');
        var auth = m[2] || '', at = auth.lastIndexOf('@');
        var user = at < 0 ? [] : auth.slice(0,at).split(':');
        var host = auth.slice(at+1);
        var port = /:(\d+)$/.exec(host);
        obj._parts = {
            href:href, protocol:m[1], host:host, hostname:port ? host.slice(0,port.index) : host,
            port:port ? port[1] : '', username:user.shift() || '', password:user.join(':'),
            pathname:m[3], search:m[4] || '', hash:m[5] || '', authority:m[2] !== undefined,
            origin:/^(https?|ftp|wss?):$/i.test(m[1]) ? m[1]+'//'+host : 'null'
        };
        if (obj._params && !obj._updating) {
            var list = obj._params, keys = [];
            list.forEach(function (_, k) { keys.push(k); });
            keys.forEach(function (k) { g.URLSearchParams.prototype['delete'].call(list,k); });
            new g.URLSearchParams(obj.search).forEach(function (v,k) {
                g.URLSearchParams.prototype.append.call(list,k,v);
            });
        }
    }
    function URL(value,base) {
        if (!(this instanceof URL)) throw new TypeError('Expected new URL');
        setURL(this,value,base);
    }
    function change(obj,key,value) {
        if (key === 'href') { setURL(obj,value); return; }
        var p = Object.assign({},obj._parts);
        value = String(value);
        if (key === 'search') value = value ? '?' + value.replace(/^\?/,'').replace(/#/g,'%23') : '';
        if (key === 'hash') value = value ? '#' + value.replace(/^#/,'') : '';
        if (key === 'pathname') {
            if (p.authority && value.charAt(0) !== '/') value = '/' + value;
            value = value.replace(/\?/g,'%3F').replace(/#/g,'%23');
        }
        if (key === 'protocol') {
            value = value.replace(/:$/,'') + ':';
            if (!/^[a-z][a-z0-9+.-]*:$/i.test(value)) return;
        }
        if (key === 'port' && (!/^\d*$/.test(value) || Number(value)>65535)) return;
        if ((key === 'hostname' || key === 'host') && /[\/?#@\s]/.test(value)) return;
        if (key === 'username' || key === 'password') value = encodeURIComponent(value);
        p[key] = value;
        if (key === 'hostname' || key === 'port') p.host = p.hostname + (p.port ? ':'+p.port : '');
        var creds = p.username + (p.password ? ':' + p.password : '');
        setURL(obj,p.protocol+(p.authority ? '//' + (creds ? creds+'@' : '')+p.host : '')+
            p.pathname+p.search+p.hash);
    }
    'href protocol host hostname port username password pathname search hash origin'.split(' ').forEach(function (key) {
        Object.defineProperty(URL.prototype,key,{
            enumerable:true, configurable:true,
            get:function () { return this._parts[key]; },
            set:key==='origin' ? undefined : function (v) { change(this,key,v); }
        });
    });
    Object.defineProperty(URL.prototype,'searchParams',{get:function () {
        if (!this._params) {
            var url=this, params=this._params=new g.URLSearchParams(this.search);
            ['append','delete','set','sort'].forEach(function (k) {
                var fn = params[k];
                if (!fn) return;
                Object.defineProperty(params,k,{value:function () {
                    if (url._updating) return fn.apply(params,arguments);
                    url._updating = true;
                    try {
                        var result = fn.apply(params,arguments);
                        url.search = params.toString();
                        return result;
                    } finally { url._updating = false; }
                }});
            });
        }
        return this._params;
    }});
    URL.prototype.toString = URL.prototype.toJSON = function () { return this.href; };
    URL.parse = function (s,base) { try { return new URL(s,base); } catch (e) { return null; } };
    URL.canParse = function (s,base) { return !!URL.parse(s,base); };
    try { Object.defineProperty(g,'URL',{value:URL,writable:true,configurable:true}); } catch (ignore) {}
})(window);

/* In the absence of independent pinch zoom the visual viewport follows
 * the layout viewport. Poll only while a listener needs notifications. */
;(function (g) {
    var nativeScroll=g.scrollTo, generation=0, view={}, timer=null;
    var listeners={scroll:[],resize:[]}, handlers={}, last;
    function prop(o,k,d) {
        d.configurable=true;
        try { Object.defineProperty(o,k,d); } catch (ignored) {}
    }
    function dimensions() {
        return [g.pageXOffset,g.pageYOffset,g.innerWidth,g.innerHeight];
    }
    function notify(type) {
        var event={type:type,target:view,currentTarget:view,timeStamp:Date.now()};
        var list=listeners[type].slice();
        if (handlers[type]) list.push(handlers[type]);
        list.forEach(function (f) {
            try {
                if (typeof f==='function') f.call(view,event);
                else f.handleEvent(event);
            } catch (ignored) {}
        });
    }
    function watch() {
        if (timer!==null) return;
        if (!listeners.scroll.length && !listeners.resize.length &&
            !handlers.scroll && !handlers.resize) { last=null; return; }
        if (!last) last=dimensions();
        timer=g.setTimeout(function () {
            var old=last, now=last=dimensions();
            if (old[2]!==now[2] || old[3]!==now[3]) notify('resize');
            if (old[0]!==now[0] || old[1]!==now[1]) notify('scroll');
            timer=null;
            watch();
        },50);
    }
    ['scroll','resize'].forEach(function (k) {
        prop(view,'on'+k,{get:function () { return handlers[k] || null; },
            set:function (f) { handlers[k]=typeof f==='function'?f:null; watch(); }});
    });
    view.addEventListener=function (k,f) {
        if ((k==='resize'||k==='scroll') && f && listeners[k].indexOf(f)<0) {
            listeners[k].push(f);
            watch();
        }
    };
    view.removeEventListener=function (k,f) {
        if (k!=='resize' && k!=='scroll') return;
        var i=listeners[k].indexOf(f);
        if (i>=0) listeners[k].splice(i,1);
    };
    var fields={width:'innerWidth',height:'innerHeight',pageLeft:'pageXOffset',pageTop:'pageYOffset'};
    Object.keys(fields).forEach(function (k) {
        prop(view,k,{get:function () { return g[fields[k]]; }});
    });
    prop(view,'offsetLeft',{value:0});
    prop(view,'offsetTop',{value:0});
    prop(view,'scale',{value:1});
    prop(g,'visualViewport',{value:view});
    if (typeof nativeScroll!=='function') return;
    function move(relative,x,y) {
        var fromX=g.pageXOffset, fromY=g.pageYOffset, behavior='auto';
        if (x && typeof x==='object') {
            var options=x;
            if (options.behavior!==undefined) behavior=String(options.behavior);
            x=options.left;
            y=options.top;
        }
        if (behavior!=='smooth' && behavior!=='instant' && behavior!=='auto')
            throw new TypeError('Invalid scroll behavior');
        if (behavior==='auto') {
            try { behavior=g.getComputedStyle(g.document.documentElement).scrollBehavior; }
            catch (ignored) {}
        }
        function coordinate(v,start) {
            if (v===undefined) return start;
            v=Number(v);
            return (relative?start:0)+(isFinite(v)?v:0);
        }
        x=coordinate(x,fromX);
        y=coordinate(y,fromY);
        var id=++generation, started=Date.now();
        if (behavior!=='smooth' || typeof g.requestAnimationFrame!=='function') {
            nativeScroll.call(g,x,y);
            return;
        }
        function frame() {
            if (id!==generation) return;
            var t=Math.max(0,Math.min(1,(Date.now()-started)/280)), k=t*t*(3-2*t);
            nativeScroll.call(g,fromX+(x-fromX)*k,fromY+(y-fromY)*k);
            if (t<1) g.requestAnimationFrame(frame);
        }
        g.requestAnimationFrame(frame);
    }
    function scroll(x,y) { move(false,x,y); }
    prop(g,'scrollTo',{writable:true,value:scroll});
    prop(g,'scroll',{writable:true,value:scroll});
    prop(g,'scrollBy',{writable:true,value:function (x,y) { move(true,x,y); }});
})(window);

/* MDN Web API Wave 2: Blob/File/FileReader, FormData, EventTarget/PointerEvent,
 * CSS.escape/supports, CookieStore, LockManager, MediaCapabilities, ES2023+ builtins */
(function (g) {
    /* 1. ES2023-2024 Builtins */
    try {
        if (g.Promise && !g.Promise.withResolvers) {
            g.Promise.withResolvers = function () {
                var resolve, reject;
                var promise = new this(function (res, rej) { resolve = res; reject = rej; });
                return { promise: promise, resolve: resolve, reject: reject };
            };
        }
        if (!Array.prototype.toReversed) {
            Array.prototype.toReversed = function () { return Array.prototype.slice.call(this).reverse(); };
        }
        if (!Array.prototype.toSorted) {
            Array.prototype.toSorted = function (cmp) { return Array.prototype.slice.call(this).sort(cmp); };
        }
        if (!Array.prototype.toSpliced) {
            Array.prototype.toSpliced = function (start, deleteCount) {
                var copy = Array.prototype.slice.call(this);
                var args = Array.prototype.slice.call(arguments);
                Array.prototype.splice.apply(copy, args);
                return copy;
            };
        }
        if (!Array.prototype.with) {
            Array.prototype.with = function (index, value) {
                var copy = Array.prototype.slice.call(this);
                var len = copy.length;
                var idx = Number(index) | 0;
                if (idx < 0) idx += len;
                if (idx < 0 || idx >= len) throw new RangeError('Invalid index');
                copy[idx] = value;
                return copy;
            };
        }
        if (!Object.groupBy) {
            Object.groupBy = function (items, cb) {
                var out = Object.create(null);
                var arr = Array.from(items || []);
                for (var i = 0; i < arr.length; i++) {
                    var key = String(cb(arr[i], i));
                    if (!out[key]) out[key] = [];
                    out[key].push(arr[i]);
                }
                return out;
            };
        }
        if (typeof Number.MAX_SAFE_INTEGER === 'undefined') Number.MAX_SAFE_INTEGER = 9007199254740991;
        if (typeof Number.MIN_SAFE_INTEGER === 'undefined') Number.MIN_SAFE_INTEGER = -9007199254740991;
        if (!Number.isSafeInteger) {
            Number.isSafeInteger = function (v) {
                return Number.isInteger(v) && Math.abs(v) <= Number.MAX_SAFE_INTEGER;
            };
        }
        if (!Math.hypot) {
            Math.hypot = function () {
                var sum = 0;
                for (var i = 0; i < arguments.length; i++) {
                    var n = Number(arguments[i]);
                    if (n === Infinity || n === -Infinity) return Infinity;
                    sum += n * n;
                }
                return Math.sqrt(sum);
            };
        }
        if (!Math.cbrt) {
            Math.cbrt = function (x) {
                x = Number(x);
                return x < 0 ? -Math.pow(-x, 1 / 3) : Math.pow(x, 1 / 3);
            };
        }
        if (!Math.log2) Math.log2 = function (x) { return Math.log(x) * Math.LOG2E; };
        if (!Math.log10) Math.log10 = function (x) { return Math.log(x) * Math.LOG10E; };
        if (!Math.expm1) Math.expm1 = function (x) { return Math.exp(x) - 1; };
        if (!Math.log1p) Math.log1p = function (x) { return Math.log(1 + Number(x)); };
    } catch (e) {}

    /* 2. Console extras */
    try {
        if (g.console) {
            var timers = Object.create(null);
            if (!g.console.assert) {
                g.console.assert = function (cond) {
                    if (!cond && g.console.warn) {
                        var rest = Array.prototype.slice.call(arguments, 1);
                        g.console.warn('Assertion failed: ' + rest.join(' '));
                    }
                };
            }
            if (!g.console.time) {
                g.console.time = function (label) { timers[String(label || 'default')] = Date.now(); };
            }
            if (!g.console.timeEnd) {
                g.console.timeEnd = function (label) {
                    var k = String(label || 'default');
                    if (k in timers) {
                        var ms = Date.now() - timers[k];
                        delete timers[k];
                        if (g.console.log) g.console.log(k + ': ' + ms + 'ms');
                    }
                };
            }
            if (!g.console.table) g.console.table = function (d) { if (g.console.log) g.console.log(d); };
            if (!g.console.dir) g.console.dir = function (d) { if (g.console.log) g.console.log(d); };
            if (!g.console.group) g.console.group = function () {};
            if (!g.console.groupCollapsed) g.console.groupCollapsed = function () {};
            if (!g.console.groupEnd) g.console.groupEnd = function () {};
        }
    } catch (e) {}

    /* 3. Blob, File, FileReader & URL.createObjectURL / revokeObjectURL */
    try {
        function concatBytes(parts) {
            var chunks = [], total = 0, enc = new g.TextEncoder();
            parts = parts || [];
            for (var i = 0; i < parts.length; i++) {
                var p = parts[i], u8;
                if (p instanceof g.Blob) {
                    u8 = p._bytes;
                } else if (p instanceof ArrayBuffer) {
                    u8 = new Uint8Array(p);
                } else if (ArrayBuffer.isView && ArrayBuffer.isView(p)) {
                    u8 = new Uint8Array(p.buffer, p.byteOffset, p.byteLength);
                } else {
                    u8 = enc.encode(String(p));
                }
                chunks.push(u8);
                total += u8.length;
            }
            var out = new Uint8Array(total), off = 0;
            for (var j = 0; j < chunks.length; j++) {
                out.set(chunks[j], off);
                off += chunks[j].length;
            }
            return out;
        }
        g.Blob = function Blob(parts, opts) {
            opts = opts || {};
            this._bytes = concatBytes(parts);
            this.size = this._bytes.length;
            this.type = opts.type ? String(opts.type).toLowerCase() : '';
        };
        g.Blob.prototype.slice = function (start, end, type) {
            var s = start === undefined ? 0 : Number(start) | 0;
            var e = end === undefined ? this.size : Number(end) | 0;
            if (s < 0) s = Math.max(this.size + s, 0);
            if (e < 0) e = Math.max(this.size + e, 0);
            var sub = this._bytes.subarray(s, e);
            return new g.Blob([sub], { type: type || '' });
        };
        g.Blob.prototype.arrayBuffer = function () {
            var copy = new Uint8Array(this._bytes);
            return g.Promise.resolve(copy.buffer);
        };
        g.Blob.prototype.text = function () {
            return g.Promise.resolve(new g.TextDecoder().decode(this._bytes));
        };
        g.File = function File(parts, name, opts) {
            opts = opts || {};
            g.Blob.call(this, parts, opts);
            this.name = String(name || '');
            this.lastModified = opts.lastModified !== undefined ? Number(opts.lastModified) : Date.now();
        };
        g.File.prototype = Object.create(g.Blob.prototype);
        g.File.prototype.constructor = g.File;

        g.FileReader = function FileReader() {
            this.readyState = 0;
            this.result = null;
            this.error = null;
            this.onload = null;
            this.onloadend = null;
            this.onerror = null;
            this._listeners = Object.create(null);
        };
        g.FileReader.EMPTY = 0;
        g.FileReader.LOADING = 1;
        g.FileReader.DONE = 2;
        g.FileReader.prototype.addEventListener = function (t, fn) {
            if (typeof fn !== 'function') return;
            if (!this._listeners[t]) this._listeners[t] = [];
            this._listeners[t].push(fn);
        };
        g.FileReader.prototype.removeEventListener = function (t, fn) {
            var ls = this._listeners[t];
            if (!ls) return;
            var i = ls.indexOf(fn);
            if (i >= 0) ls.splice(i, 1);
        };
        g.FileReader.prototype._finish = function (res) {
            var self = this;
            self.readyState = 1;
            g.queueMicrotask(function () {
                self.result = res;
                self.readyState = 2;
                var ev = { type: 'load', target: self };
                if (typeof self.onload === 'function') try { self.onload(ev); } catch (e) {}
                var ls = self._listeners.load;
                if (ls) for (var i = 0; i < ls.length; i++) try { ls[i].call(self, ev); } catch (e) {}
                if (typeof self.onloadend === 'function') try { self.onloadend({ type: 'loadend', target: self }); } catch (e) {}
            });
        };
        g.FileReader.prototype.readAsText = function (blob) {
            var bytes = blob && blob._bytes ? blob._bytes : new Uint8Array(0);
            this._finish(new g.TextDecoder().decode(bytes));
        };
        g.FileReader.prototype.readAsArrayBuffer = function (blob) {
            var bytes = blob && blob._bytes ? new Uint8Array(blob._bytes) : new Uint8Array(0);
            this._finish(bytes.buffer);
        };
        g.FileReader.prototype.readAsDataURL = function (blob) {
            var bytes = blob && blob._bytes ? blob._bytes : new Uint8Array(0);
            var bin = '';
            for (var i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
            var mime = (blob && blob.type) ? blob.type : 'application/octet-stream';
            this._finish('data:' + mime + ';base64,' + g.btoa(bin));
        };

        if (g.URL) {
            var blobUrls = Object.create(null);
            var blobSeq = 0;
            if (!g.URL.createObjectURL) {
                g.URL.createObjectURL = function (blob) {
                    var id = 'blob:' + ((g.location && g.location.origin) || 'null') + '/' + (++blobSeq);
                    blobUrls[id] = blob;
                    return id;
                };
            }
            if (!g.URL.revokeObjectURL) {
                g.URL.revokeObjectURL = function (url) { delete blobUrls[String(url)]; };
            }
        }
    } catch (e) {}

    /* 4. FormData */
    try {
        if (typeof g.FormData !== 'function') {
            g.FormData = function FormData(form) {
                this._entries = [];
                if (form) {
                    var controls = [];
                    (function walk(node) {
                        var c = node ? node.firstChild : null;
                        while (c) {
                            if (c.nodeType === 1) {
                                var tag = String(c.tagName || c.nodeName || '').toUpperCase();
                                if (tag === 'INPUT' || tag === 'SELECT' || tag === 'TEXTAREA') {
                                    controls.push(c);
                                }
                                walk(c);
                            }
                            c = c.nextSibling;
                        }
                    })(form);
                    for (var i = 0; i < controls.length; i++) {
                        var el = controls[i];
                        var name = el.name || (el.getAttribute && el.getAttribute('name'));
                        if (!name || el.disabled) continue;
                        var t = String(el.type || (el.getAttribute && el.getAttribute('type')) || '').toLowerCase();
                        if ((t === 'checkbox' || t === 'radio') && !el.checked) continue;
                        if (t === 'submit' || t === 'button' || t === 'reset') continue;
                        var val = (el.value !== undefined && el.value !== null) ? el.value : ((el.getAttribute && el.getAttribute('value')) || '');
                        this.append(name, val);
                    }
                }
            };
            g.FormData.prototype.append = function (name, value) {
                this._entries.push([String(name), value instanceof g.Blob ? value : String(value)]);
            };
            g.FormData.prototype.set = function (name, value) {
                var k = String(name), v = value instanceof g.Blob ? value : String(value), replaced = false, out = [];
                for (var i = 0; i < this._entries.length; i++) {
                    if (this._entries[i][0] === k) {
                        if (!replaced) { out.push([k, v]); replaced = true; }
                    } else out.push(this._entries[i]);
                }
                if (!replaced) out.push([k, v]);
                this._entries = out;
            };
            g.FormData.prototype.get = function (name) {
                var k = String(name);
                for (var i = 0; i < this._entries.length; i++) {
                    if (this._entries[i][0] === k) return this._entries[i][1];
                }
                return null;
            };
            g.FormData.prototype.getAll = function (name) {
                var k = String(name), out = [];
                for (var i = 0; i < this._entries.length; i++) {
                    if (this._entries[i][0] === k) out.push(this._entries[i][1]);
                }
                return out;
            };
            g.FormData.prototype.has = function (name) { return this.get(name) !== null; };
            g.FormData.prototype.delete = function (name) {
                var k = String(name);
                this._entries = this._entries.filter(function (e) { return e[0] !== k; });
            };
            g.FormData.prototype.forEach = function (fn, thisArg) {
                for (var i = 0; i < this._entries.length; i++) {
                    fn.call(thisArg, this._entries[i][1], this._entries[i][0], this);
                }
            };
            g.FormData.prototype.keys = function () { return this._entries.map(function (e) { return e[0]; }); };
            g.FormData.prototype.values = function () { return this._entries.map(function (e) { return e[1]; }); };
            g.FormData.prototype.entries = function () { return this._entries.slice(); };
        }
    } catch (e) {}

    /* 5. EventTarget, Event, UIEvent, FocusEvent, PointerEvent constructors */
    try {
        g.EventTarget = function EventTarget() {
            this._nsEvMap = Object.create(null);
        };
        g.EventTarget.prototype.addEventListener = function (type, fn, opts) {
            if (typeof fn !== 'function' && !(fn && typeof fn.handleEvent === 'function')) return;
            if (!this._nsEvMap) this._nsEvMap = Object.create(null);
            var k = String(type);
            if (!this._nsEvMap[k]) this._nsEvMap[k] = [];
            var once = !!(opts && typeof opts === 'object' && opts.once);
            for (var i = 0; i < this._nsEvMap[k].length; i++) {
                if (this._nsEvMap[k][i].fn === fn) return;
            }
            this._nsEvMap[k].push({ fn: fn, once: once });
        };
        g.EventTarget.prototype.removeEventListener = function (type, fn) {
            if (!this._nsEvMap) return;
            var list = this._nsEvMap[String(type)];
            if (!list) return;
            for (var i = 0; i < list.length; i++) {
                if (list[i].fn === fn) { list.splice(i, 1); return; }
            }
        };
        g.EventTarget.prototype.dispatchEvent = function (ev) {
            if (!ev || !ev.type) return true;
            if (!this._nsEvMap) return true;
            var list = (this._nsEvMap[String(ev.type)] || []).slice();
            for (var i = 0; i < list.length; i++) {
                var item = list[i];
                if (item.once) this.removeEventListener(ev.type, item.fn);
                try {
                    if (typeof item.fn === 'function') item.fn.call(this, ev);
                    else item.fn.handleEvent(ev);
                } catch (e) {}
            }
            return !ev.defaultPrevented;
        };

        var makeSimpleEvent = function (type, params) {
            params = params || {};
            var evt;
            try {
                evt = g.document.createEvent('Event');
                evt.initEvent(String(type), !!params.bubbles, !!params.cancelable);
            } catch (err) {
                evt = {
                    type: String(type), bubbles: !!params.bubbles, cancelable: !!params.cancelable,
                    defaultPrevented: false,
                    preventDefault: function () { if (this.cancelable) this.defaultPrevented = true; },
                    stopPropagation: function () {}, stopImmediatePropagation: function () {}
                };
            }
            return evt;
        };
        g.Event = function Event(type, params) { return makeSimpleEvent(type, params); };
        g.UIEvent = function UIEvent(type, params) {
            var ev = makeSimpleEvent(type, params);
            ev.detail = (params && params.detail) || 0;
            ev.view = (params && params.view) || g;
            return ev;
        };
        g.FocusEvent = function FocusEvent(type, params) {
            var ev = g.UIEvent(type, params);
            ev.relatedTarget = (params && params.relatedTarget) || null;
            return ev;
        };
        g.PointerEvent = function PointerEvent(type, params) {
            params = params || {};
            var ev = new g.MouseEvent(type, params);
            ev.pointerId = Number(params.pointerId || 1);
            ev.width = Number(params.width || 1);
            ev.height = Number(params.height || 1);
            ev.pressure = Number(params.pressure || 0);
            ev.pointerType = String(params.pointerType || 'touch');
            ev.isPrimary = params.isPrimary !== undefined ? !!params.isPrimary : true;
            ev.persistentDeviceId = 0;
            ev.getCoalescedEvents = function () { return [ev]; };
            return ev;
        };
    } catch (e) {}

    /* 6. CSS.escape & CSS.supports */
    try {
        if (typeof g.CSS !== 'object' || !g.CSS) g.CSS = {};
        if (typeof g.CSS.escape !== 'function') {
            g.CSS.escape = function (value) {
                var str = String(value), len = str.length, out = '';
                for (var i = 0; i < len; i++) {
                    var c = str.charCodeAt(i);
                    if (c === 0x0000) { out += '\uFFFD'; continue; }
                    if ((c >= 0x0001 && c <= 0x001F) || c === 0x007F ||
                        (i === 0 && c >= 0x0030 && c <= 0x0039) ||
                        (i === 1 && c >= 0x0030 && c <= 0x0039 && str.charCodeAt(0) === 0x002D)) {
                        out += '\\' + c.toString(16) + ' ';
                    } else if (i === 0 && len === 1 && c === 0x002D) {
                        out += '\\' + str.charAt(i);
                    } else if (c >= 0x0080 || c === 0x002D || c === 0x005F ||
                               (c >= 0x0030 && c <= 0x0039) ||
                               (c >= 0x0041 && c <= 0x005A) ||
                               (c >= 0x0061 && c <= 0x007A)) {
                        out += str.charAt(i);
                    } else {
                        out += '\\' + str.charAt(i);
                    }
                }
                return out;
            };
        }
        if (typeof g.CSS.supports !== 'function') {
            g.CSS.supports = function (prop, val) {
                var p, v;
                if (arguments.length === 1) {
                    var s = String(prop).trim().replace(/^\((.*)\)$/, '$1');
                    var idx = s.indexOf(':');
                    if (idx < 0) return false;
                    p = s.slice(0, idx).trim();
                    v = s.slice(idx + 1).trim();
                } else {
                    p = String(prop).trim();
                    v = String(val).trim();
                }
                if (!p || !v) return false;
                if (p.indexOf('--') === 0) return true;
                try {
                    var el = g.document.createElement('div');
                    var camel = p.toLowerCase().replace(/-([a-z])/g, function (_, c) { return c.toUpperCase(); });
                    return (camel in el.style);
                } catch (err) {
                    return false;
                }
            };
        }
    } catch (e) {}

    /* 7. CookieStore, LockManager (navigator.locks), MediaCapabilities */
    try {
        if (!g.cookieStore) {
            var parseCookies = function () {
                var raw = (g.document && g.document.cookie) ? String(g.document.cookie) : '';
                var list = [];
                if (!raw) return list;
                var parts = raw.split(';');
                for (var i = 0; i < parts.length; i++) {
                    var kv = parts[i].trim();
                    if (!kv) continue;
                    var eq = kv.indexOf('=');
                    var name = eq >= 0 ? kv.slice(0, eq).trim() : kv;
                    var val = eq >= 0 ? kv.slice(eq + 1).trim() : '';
                    list.push({ name: name, value: val, path: '/' });
                }
                return list;
            };
            g.cookieStore = {
                getAll: function (query) {
                    var all = parseCookies();
                    var name = typeof query === 'string' ? query : (query && query.name);
                    if (name) all = all.filter(function (c) { return c.name === name; });
                    return g.Promise.resolve(all);
                },
                get: function (query) {
                    return this.getAll(query).then(function (list) { return list.length ? list[0] : null; });
                },
                set: function (nameOrOpts, value) {
                    var n = typeof nameOrOpts === 'object' ? nameOrOpts.name : String(nameOrOpts);
                    var v = typeof nameOrOpts === 'object' ? nameOrOpts.value : String(value || '');
                    try { g.document.cookie = n + '=' + v + '; path=/'; } catch (e) {}
                    return g.Promise.resolve();
                },
                delete: function (nameOrOpts) {
                    var n = typeof nameOrOpts === 'object' ? nameOrOpts.name : String(nameOrOpts);
                    try { g.document.cookie = n + '=; expires=Thu, 01 Jan 1970 00:00:00 GMT; path=/'; } catch (e) {}
                    return g.Promise.resolve();
                }
            };
        }
        if (g.navigator) {
            if (!g.navigator.locks) {
                var activeLocks = [];
                g.navigator.locks = {
                    request: function (name, optsOrCb, maybeCb) {
                        var cb = typeof optsOrCb === 'function' ? optsOrCb : maybeCb;
                        var mode = (optsOrCb && typeof optsOrCb === 'object' && optsOrCb.mode) || 'exclusive';
                        if (typeof cb !== 'function') return g.Promise.reject(new TypeError('Callback required'));
                        var lock = { name: String(name), mode: mode };
                        activeLocks.push(lock);
                        return g.Promise.resolve().then(function () { return cb(lock); }).then(
                            function (res) {
                                var idx = activeLocks.indexOf(lock);
                                if (idx >= 0) activeLocks.splice(idx, 1);
                                return res;
                            },
                            function (err) {
                                var idx = activeLocks.indexOf(lock);
                                if (idx >= 0) activeLocks.splice(idx, 1);
                                throw err;
                            }
                        );
                    },
                    query: function () {
                        return g.Promise.resolve({ held: activeLocks.slice(), pending: [] });
                    }
                };
            }
            if (!g.navigator.mediaCapabilities) {
                g.navigator.mediaCapabilities = {
                    decodingInfo: function (cfg) {
                        var ok = !!(cfg && (cfg.video || cfg.audio));
                        return g.Promise.resolve({ supported: ok, smooth: ok, powerEfficient: false });
                    }
                };
            }
        }
    } catch (e) {}

    /* 8. MutationObserver (replaces NetSurf's Bad-constructor stub) */
    try {
        var moList = [];
        function moMatch(obs, target, type) {
            for (var i = 0; i < obs._targets.length; i++) {
                var item = obs._targets[i];
                if (type === 'childList' && !item.opts.childList) continue;
                if (type === 'attributes' && !item.opts.attributes) continue;
                if (item.target === target) return true;
                if (item.opts.subtree) {
                    var p = target ? target.parentNode : null;
                    while (p) {
                        if (p === item.target) return true;
                        p = p.parentNode;
                    }
                }
            }
            return false;
        }
        function moNotify(rec) {
            for (var i = 0; i < moList.length; i++) {
                var obs = moList[i];
                if (!moMatch(obs, rec.target, rec.type)) continue;
                obs._queue.push(rec);
                if (!obs._scheduled) {
                    obs._scheduled = true;
                    (function (o) {
                        g.queueMicrotask(function () {
                            o._scheduled = false;
                            if (!o._queue.length) return;
                            var batch = o._queue.splice(0);
                            try { o._cb(batch, o); } catch (e) {}
                        });
                    })(obs);
                }
            }
        }
        var moHooked = false;
        function moWrapObj(obj) {
            if (!obj || obj.__nsMoWrapped) return;
            obj.__nsMoWrapped = true;
            function wrapMethod(name, type) {
                var orig = obj[name];
                if (typeof orig !== 'function') return;
                try {
                    Object.defineProperty(obj, name, {
                        configurable: true,
                        writable: true,
                        value: function () {
                            var r = orig.apply(this, arguments);
                            if (moList.length) {
                                if (type === 'childList') {
                                    var isRem = (name === 'removeChild');
                                    moNotify({
                                        type: 'childList', target: this,
                                        addedNodes: isRem ? [] : [arguments[0]],
                                        removedNodes: isRem ? [arguments[0]] : [],
                                        attributeName: null
                                    });
                                } else {
                                    moNotify({
                                        type: 'attributes', target: this,
                                        addedNodes: [], removedNodes: [],
                                        attributeName: String(arguments[0])
                                    });
                                }
                            }
                            return r;
                        }
                    });
                } catch (e) {}
            }
            wrapMethod('appendChild', 'childList');
            wrapMethod('insertBefore', 'childList');
            wrapMethod('removeChild', 'childList');
            wrapMethod('setAttribute', 'attributes');
            wrapMethod('removeAttribute', 'attributes');
        }
        function moInstallHooks(target) {
            moWrapObj(target);
            if (!moHooked) {
                moHooked = true;
                try {
                    var nproto = Object.getPrototypeOf(g.document.createElement('div'));
                    while (nproto && !Object.prototype.hasOwnProperty.call(nproto, 'appendChild'))
                        nproto = Object.getPrototypeOf(nproto);
                    if (nproto) moWrapObj(nproto);
                    var eproto = Object.getPrototypeOf(g.document.createElement('div'));
                    while (eproto && !Object.prototype.hasOwnProperty.call(eproto, 'setAttribute'))
                        eproto = Object.getPrototypeOf(eproto);
                    if (eproto) moWrapObj(eproto);
                } catch (e) {}
            }
        }
        g.MutationObserver = function MutationObserver(cb) {
            if (typeof cb !== 'function') throw new TypeError('Callback must be a function');
            this._cb = cb;
            this._targets = [];
            this._queue = [];
            this._scheduled = false;
        };
        g.MutationObserver.prototype.observe = function (target, opts) {
            if (!target) throw new TypeError('Target required');
            moInstallHooks(target);
            this._targets.push({ target: target, opts: opts || { childList: true, attributes: true } });
            if (moList.indexOf(this) < 0) moList.push(this);
        };
        g.MutationObserver.prototype.disconnect = function () {
            this._targets = [];
            this._queue = [];
            var idx = moList.indexOf(this);
            if (idx >= 0) moList.splice(idx, 1);
        };
        g.MutationObserver.prototype.takeRecords = function () {
            return this._queue.splice(0);
        };
    } catch (e) {}

    /* MDN Web API Wave 3: Geometry (DOMRect/DOMPoint/DOMMatrix), NodeFilter/TreeWalker,
     * Range/Selection, Intl, HTMLCanvasElement.toDataURL */
    try {
        /* 1. Geometry Interfaces */
        if (typeof g.DOMRectReadOnly !== 'function') {
            g.DOMRectReadOnly = function DOMRectReadOnly(x, y, width, height) {
                this.x = Number(x || 0);
                this.y = Number(y || 0);
                this.width = Number(width || 0);
                this.height = Number(height || 0);
            };
            Object.defineProperties(g.DOMRectReadOnly.prototype, {
                top: { get: function () { return Math.min(this.y, this.y + this.height); } },
                right: { get: function () { return Math.max(this.x, this.x + this.width); } },
                bottom: { get: function () { return Math.max(this.y, this.y + this.height); } },
                left: { get: function () { return Math.min(this.x, this.x + this.width); } }
            });
            g.DOMRectReadOnly.prototype.toJSON = function () {
                return { x: this.x, y: this.y, width: this.width, height: this.height,
                         top: this.top, right: this.right, bottom: this.bottom, left: this.left };
            };
            g.DOMRectReadOnly.fromRect = function (o) {
                o = o || {};
                return new g.DOMRectReadOnly(o.x, o.y, o.width, o.height);
            };
        }
        if (typeof g.DOMRect !== 'function') {
            g.DOMRect = function DOMRect(x, y, width, height) {
                g.DOMRectReadOnly.call(this, x, y, width, height);
            };
            g.DOMRect.prototype = Object.create(g.DOMRectReadOnly.prototype);
            g.DOMRect.prototype.constructor = g.DOMRect;
            g.DOMRect.fromRect = function (o) {
                o = o || {};
                return new g.DOMRect(o.x, o.y, o.width, o.height);
            };
        }
        if (typeof g.DOMPointReadOnly !== 'function') {
            g.DOMPointReadOnly = function DOMPointReadOnly(x, y, z, w) {
                this.x = Number(x || 0);
                this.y = Number(y || 0);
                this.z = Number(z || 0);
                this.w = w === undefined ? 1 : Number(w);
            };
            g.DOMPointReadOnly.prototype.toJSON = function () {
                return { x: this.x, y: this.y, z: this.z, w: this.w };
            };
            g.DOMPointReadOnly.fromPoint = function (o) {
                o = o || {};
                return new g.DOMPointReadOnly(o.x, o.y, o.z, o.w);
            };
        }
        if (typeof g.DOMPoint !== 'function') {
            g.DOMPoint = function DOMPoint(x, y, z, w) {
                g.DOMPointReadOnly.call(this, x, y, z, w);
            };
            g.DOMPoint.prototype = Object.create(g.DOMPointReadOnly.prototype);
            g.DOMPoint.prototype.constructor = g.DOMPoint;
            g.DOMPoint.fromPoint = function (o) {
                o = o || {};
                return new g.DOMPoint(o.x, o.y, o.z, o.w);
            };
        }
        if (typeof g.DOMMatrix !== 'function') {
            g.DOMMatrix = function DOMMatrix(init) {
                this.a = 1; this.b = 0; this.c = 0; this.d = 1; this.e = 0; this.f = 0;
                this.is2D = true;
                if (Array.isArray(init) && init.length >= 6) {
                    this.a = Number(init[0]); this.b = Number(init[1]);
                    this.c = Number(init[2]); this.d = Number(init[3]);
                    this.e = Number(init[4]); this.f = Number(init[5]);
                }
            };
            g.DOMMatrix.prototype.translate = function (tx, ty) {
                tx = Number(tx || 0); ty = Number(ty || 0);
                return new g.DOMMatrix([
                    this.a, this.b, this.c, this.d,
                    this.a * tx + this.c * ty + this.e,
                    this.b * tx + this.d * ty + this.f
                ]);
            };
            g.DOMMatrix.prototype.scale = function (sx, sy) {
                sx = Number(sx === undefined ? 1 : sx);
                sy = Number(sy === undefined ? sx : sy);
                return new g.DOMMatrix([this.a * sx, this.b * sx, this.c * sy, this.d * sy, this.e, this.f]);
            };
            g.DOMMatrix.prototype.transformPoint = function (pt) {
                pt = pt || {};
                var x = Number(pt.x || 0), y = Number(pt.y || 0);
                return new g.DOMPoint(this.a * x + this.c * y + this.e, this.b * x + this.d * y + this.f, 0, 1);
            };
        }
    } catch (e) {}

    /* 2. NodeFilter & document.createTreeWalker / createNodeIterator */
    try {
        g.NodeFilter = {
            FILTER_ACCEPT: 1, FILTER_REJECT: 2, FILTER_SKIP: 3,
            SHOW_ALL: 0xFFFFFFFF, SHOW_ELEMENT: 1, SHOW_TEXT: 4, SHOW_COMMENT: 128
        };
        function collectFlat(root, whatToShow, filter) {
            var list = [];
            var mask = whatToShow === undefined ? 0xFFFFFFFF : (whatToShow >>> 0);
            function accept(n) {
                var bit = n.nodeType === 1 ? 1 : (n.nodeType === 3 ? 4 : (n.nodeType === 8 ? 128 : 0));
                if (mask !== 0xFFFFFFFF && !(mask & bit)) return 3;
                if (!filter) return 1;
                if (typeof filter === 'function') return filter(n);
                if (typeof filter.acceptNode === 'function') return filter.acceptNode(n);
                return 1;
            }
            (function walk(node) {
                var c = node ? node.firstChild : null;
                while (c) {
                    var res = accept(c);
                    if (res === 1) list.push(c);
                    if (res !== 2) walk(c);
                    c = c.nextSibling;
                }
            })(root);
            return list;
        }
        var makeTreeWalker = function (root, whatToShow, filter) {
            var nodes = collectFlat(root, whatToShow, filter);
            var idx = -1;
            return {
                root: root,
                whatToShow: whatToShow === undefined ? 0xFFFFFFFF : whatToShow,
                filter: filter || null,
                currentNode: root,
                nextNode: function () {
                    if (idx + 1 < nodes.length) {
                        idx++;
                        this.currentNode = nodes[idx];
                        return this.currentNode;
                    }
                    return null;
                },
                previousNode: function () {
                    if (idx > 0) {
                        idx--;
                        this.currentNode = nodes[idx];
                        return this.currentNode;
                    }
                    return null;
                },
                firstChild: function () { return this.nextNode(); },
                lastChild: function () {
                    if (nodes.length) { idx = nodes.length - 1; this.currentNode = nodes[idx]; return this.currentNode; }
                    return null;
                },
                parentNode: function () {
                    if (this.currentNode && this.currentNode !== root && this.currentNode.parentNode) {
                        this.currentNode = this.currentNode.parentNode;
                        return this.currentNode;
                    }
                    return null;
                }
            };
        };
        Object.defineProperty(g, '__nsCreateTreeWalker', { value: makeTreeWalker, configurable: true });
        Object.defineProperty(g, '__nsCreateNodeIterator', { value: makeTreeWalker, configurable: true });
    } catch (e) {}

    /* 3. Range & Selection */
    try {
        g.Range = function Range() {
            this.startContainer = g.document;
            this.endContainer = g.document;
            this.startOffset = 0;
            this.endOffset = 0;
            this.collapsed = true;
        };
        g.Range.prototype.setStart = function (node, off) {
            this.startContainer = node; this.startOffset = Number(off || 0);
            this.collapsed = (this.startContainer === this.endContainer && this.startOffset === this.endOffset);
        };
        g.Range.prototype.setEnd = function (node, off) {
            this.endContainer = node; this.endOffset = Number(off || 0);
            this.collapsed = (this.startContainer === this.endContainer && this.startOffset === this.endOffset);
        };
        g.Range.prototype.selectNodeContents = function (node) {
            this.startContainer = node; this.endContainer = node;
            this.startOffset = 0;
            this.endOffset = node && node.childNodes ? node.childNodes.length : 0;
            this.collapsed = (this.endOffset === 0);
        };
        g.Range.prototype.selectNode = function (node) {
            this.selectNodeContents(node);
        };
        g.Range.prototype.collapse = function (toStart) {
            if (toStart) { this.endContainer = this.startContainer; this.endOffset = this.startOffset; }
            else { this.startContainer = this.endContainer; this.startOffset = this.endOffset; }
            this.collapsed = true;
        };
        g.Range.prototype.createContextualFragment = function (html) {
            var frag = g.document.createDocumentFragment();
            var tmp = g.document.createElement('div');
            tmp.innerHTML = String(html || '');
            while (tmp.firstChild) frag.appendChild(tmp.firstChild);
            return frag;
        };
        g.Range.prototype.toString = function () {
            if (this.collapsed) return '';
            if (this.startContainer && this.startContainer.textContent !== undefined) {
                return String(this.startContainer.textContent);
            }
            return '';
        };
        g.Range.prototype.getBoundingClientRect = function () {
            if (this.startContainer && typeof this.startContainer.getBoundingClientRect === 'function') {
                return this.startContainer.getBoundingClientRect();
            }
            return new g.DOMRect(0, 0, 0, 0);
        };
        Object.defineProperty(g, '__nsCreateRange', {
            value: function () { return new g.Range(); },
            configurable: true
        });
        if (typeof g.getSelection !== 'function') {
            var selRanges = [];
            var selObj = {
                get rangeCount() { return selRanges.length; },
                get isCollapsed() { return !selRanges.length || selRanges[0].collapsed; },
                getRangeAt: function (i) { return selRanges[i] || null; },
                addRange: function (r) { if (r) selRanges = [r]; },
                removeAllRanges: function () { selRanges = []; },
                empty: function () { selRanges = []; },
                selectAllChildren: function (node) {
                    var r = new g.Range();
                    r.selectNodeContents(node);
                    selRanges = [r];
                },
                toString: function () { return selRanges.length ? selRanges[0].toString() : ''; }
            };
            g.getSelection = function () { return selObj; };
            if (g.document && typeof g.document.getSelection !== 'function') {
                g.document.getSelection = g.getSelection;
            }
        }
    } catch (e) {}

    /* 4. Intl (NumberFormat, DateTimeFormat, Collator, PluralRules) */
    try {
        if (typeof g.Intl !== 'object' || !g.Intl) g.Intl = {};
        if (typeof g.Intl.NumberFormat !== 'function') {
            g.Intl.NumberFormat = function NumberFormat(locale, opts) {
                this._locale = locale || 'en-US';
                this._opts = opts || {};
            };
            g.Intl.NumberFormat.prototype.format = function (num) {
                var n = Number(num);
                if (!isFinite(n)) return String(n);
                var opts = this._opts;
                var minF = opts.minimumFractionDigits || 0;
                var maxF = opts.maximumFractionDigits !== undefined ? opts.maximumFractionDigits : Math.max(minF, 3);
                var fixed = n.toFixed(maxF);
                if (maxF > minF) {
                    fixed = fixed.replace(/(\.\d*?[1-9])0+$/, '$1').replace(/\.0+$/, '');
                    if (minF > 0) {
                        var dot = fixed.indexOf('.');
                        var curF = dot >= 0 ? fixed.length - dot - 1 : 0;
                        if (dot < 0) fixed += '.';
                        while (curF < minF) { fixed += '0'; curF++; }
                    }
                }
                var parts = fixed.split('.');
                if (opts.useGrouping !== false) {
                    parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, ',');
                }
                var s = parts.join('.');
                if (opts.style === 'percent') s = Math.round(n * 100) + '%';
                else if (opts.style === 'currency' && opts.currency) s = opts.currency + ' ' + s;
                return s;
            };
            g.Intl.NumberFormat.prototype.resolvedOptions = function () {
                return { locale: this._locale, style: this._opts.style || 'decimal' };
            };
        }
        if (typeof g.Intl.DateTimeFormat !== 'function') {
            g.Intl.DateTimeFormat = function DateTimeFormat(locale, opts) {
                this._locale = locale || 'en-US';
                this._opts = opts || {};
            };
            g.Intl.DateTimeFormat.prototype.format = function (date) {
                var d = date instanceof Date ? date : new Date(date === undefined ? Date.now() : date);
                var pad = function (v) { return v < 10 ? '0' + v : String(v); };
                return d.getFullYear() + '-' + pad(d.getMonth() + 1) + '-' + pad(d.getDate());
            };
            g.Intl.DateTimeFormat.prototype.resolvedOptions = function () {
                return { locale: this._locale, calendar: 'gregory' };
            };
        }
        if (typeof g.Intl.Collator !== 'function') {
            g.Intl.Collator = function Collator(locale) { this._locale = locale || 'en-US'; };
            g.Intl.Collator.prototype.compare = function (a, b) {
                a = String(a); b = String(b);
                return a < b ? -1 : (a > b ? 1 : 0);
            };
        }
        if (typeof g.Intl.PluralRules !== 'function') {
            g.Intl.PluralRules = function PluralRules(locale) { this._locale = locale || 'en-US'; };
            g.Intl.PluralRules.prototype.select = function (n) { return Number(n) === 1 ? 'one' : 'other'; };
        }
    } catch (e) {}

    /* 5. HTMLCanvasElement.prototype.toDataURL (called from native C binding) */
    try {
        Object.defineProperty(g, '__nsCanvasToDataURL', {
            configurable: true,
            value: function (canvas, type) {
                var w = canvas ? (canvas.width | 0) : 0, h = canvas ? (canvas.height | 0) : 0;
                if (w <= 0 || h <= 0) return 'data:,';
                var ctx = canvas.getContext ? canvas.getContext('2d') : null;
                if (!ctx || !ctx.getImageData) return 'data:,';
                var id = ctx.getImageData(0, 0, w, h);
                var data = id.data;
                var rowBytes = (w * 3 + 3) & ~3;
                var imgSize = rowBytes * h;
                var fileSize = 54 + imgSize;
                var buf = new Uint8Array(fileSize);
                buf[0] = 0x42; buf[1] = 0x4D;
                buf[2] = fileSize & 255; buf[3] = (fileSize >> 8) & 255;
                buf[4] = (fileSize >> 16) & 255; buf[5] = (fileSize >> 24) & 255;
                buf[10] = 54; buf[14] = 40;
                buf[18] = w & 255; buf[19] = (w >> 8) & 255;
                buf[22] = h & 255; buf[23] = (h >> 8) & 255;
                buf[26] = 1; buf[28] = 24;
                buf[34] = imgSize & 255; buf[35] = (imgSize >> 8) & 255;
                buf[36] = (imgSize >> 16) & 255; buf[37] = (imgSize >> 24) & 255;
                for (var y = 0; y < h; y++) {
                    var dstRow = 54 + (h - 1 - y) * rowBytes;
                    var srcRow = y * w * 4;
                    for (var x = 0; x < w; x++) {
                        var si = srcRow + x * 4, di = dstRow + x * 3;
                        buf[di] = data[si + 2];
                        buf[di + 1] = data[si + 1];
                        buf[di + 2] = data[si];
                    }
                }
                var bin = '';
                for (var i = 0; i < buf.length; i++) bin += String.fromCharCode(buf[i]);
                return 'data:image/bmp;base64,' + g.btoa(bin);
            }
        });
    } catch (e) {}

    /* MDN Web API Wave 4: AbortSignal.any, Streams API (Readable/Writable/TransformStream),
     * crypto.subtle.digest (SHA-256/SHA-1), Web Animations (Element.animate / Animation),
     * Clipboard, Fullscreen, ScreenOrientation, CustomElements & attachShadow,
     * scrollIntoView/scrollTo/scrollBy, HTMLDialogElement, EventSource */

    /* 1. AbortSignal.any */
    try {
        if (g.AbortSignal && typeof g.AbortSignal.any !== 'function') {
            g.AbortSignal.any = function (signals) {
                var ctl = new g.AbortController();
                var list = Array.prototype.slice.call(signals || []);
                for (var i = 0; i < list.length; i++) {
                    var s = list[i];
                    if (s && s.aborted) {
                        ctl.abort(s.reason);
                        return ctl.signal;
                    }
                }
                list.forEach(function (s) {
                    if (s && typeof s.addEventListener === 'function') {
                        s.addEventListener('abort', function () {
                            if (!ctl.signal.aborted) ctl.abort(s.reason);
                        });
                    }
                });
                return ctl.signal;
            };
        }
    } catch (e) {}

    /* 2. Streams API: ReadableStream, WritableStream, TransformStream */
    try {
        if (typeof g.ReadableStream !== 'function') {
            g.ReadableStream = function ReadableStream(underlyingSource) {
                this._src = underlyingSource || {};
                this._queue = [];
                this._waiters = [];
                this._closed = false;
                this._errored = false;
                this._error = undefined;
                this.locked = false;
                var self = this;
                this._controller = {
                    get desiredSize() { return self._closed ? 0 : Math.max(0, 1 - self._queue.length); },
                    enqueue: function (chunk) {
                        if (self._closed || self._errored) return;
                        if (self._waiters.length) {
                            var w = self._waiters.shift();
                            w.resolve({ value: chunk, done: false });
                        } else {
                            self._queue.push(chunk);
                        }
                    },
                    close: function () {
                        if (self._closed) return;
                        self._closed = true;
                        while (self._waiters.length) {
                            self._waiters.shift().resolve({ value: undefined, done: true });
                        }
                    },
                    error: function (err) {
                        self._errored = true;
                        self._error = err;
                        while (self._waiters.length) {
                            self._waiters.shift().reject(err);
                        }
                    }
                };
                if (typeof this._src.start === 'function') {
                    try { this._src.start(this._controller); } catch (err) { this._controller.error(err); }
                }
            };
            g.ReadableStream.prototype.getReader = function () {
                if (this.locked) throw new TypeError('ReadableStream is locked');
                this.locked = true;
                var self = this;
                return {
                    read: function () {
                        if (self._queue.length) {
                            return g.Promise.resolve({ value: self._queue.shift(), done: false });
                        }
                        if (self._errored) return g.Promise.reject(self._error);
                        if (self._closed) return g.Promise.resolve({ value: undefined, done: true });
                        if (typeof self._src.pull === 'function') {
                            try {
                                g.Promise.resolve(self._src.pull(self._controller)).catch(function (err) {
                                    self._controller.error(err);
                                });
                            } catch (err) {
                                self._controller.error(err);
                            }
                            if (self._queue.length) {
                                return g.Promise.resolve({ value: self._queue.shift(), done: false });
                            }
                            if (self._closed) return g.Promise.resolve({ value: undefined, done: true });
                        }
                        return new g.Promise(function (resolve, reject) {
                            self._waiters.push({ resolve: resolve, reject: reject });
                        });
                    },
                    cancel: function (reason) {
                        self._closed = true;
                        self._queue.length = 0;
                        if (typeof self._src.cancel === 'function') {
                            return g.Promise.resolve(self._src.cancel(reason));
                        }
                        return g.Promise.resolve();
                    },
                    releaseLock: function () { self.locked = false; },
                    get closed() { return g.Promise.resolve(); }
                };
            };
            g.ReadableStream.prototype.pipeTo = function (dest) {
                var reader = this.getReader();
                var writer = dest.getWriter();
                function pump() {
                    return reader.read().then(function (r) {
                        if (r.done) {
                            reader.releaseLock();
                            return writer.close().then(function () { writer.releaseLock(); });
                        }
                        return g.Promise.resolve(writer.write(r.value)).then(pump);
                    });
                }
                return pump();
            };
            g.ReadableStream.prototype.pipeThrough = function (pair) {
                this.pipeTo(pair.writable);
                return pair.readable;
            };
        }
        if (typeof g.WritableStream !== 'function') {
            g.WritableStream = function WritableStream(underlyingSink) {
                this._sink = underlyingSink || {};
                this.locked = false;
                this._closed = false;
                if (typeof this._sink.start === 'function') {
                    try { this._sink.start({}); } catch (e) {}
                }
            };
            g.WritableStream.prototype.getWriter = function () {
                if (this.locked) throw new TypeError('WritableStream is locked');
                this.locked = true;
                var self = this;
                return {
                    get ready() { return g.Promise.resolve(); },
                    get closed() { return g.Promise.resolve(); },
                    write: function (chunk) {
                        if (typeof self._sink.write === 'function') {
                            return g.Promise.resolve(self._sink.write(chunk, {}));
                        }
                        return g.Promise.resolve();
                    },
                    close: function () {
                        self._closed = true;
                        if (typeof self._sink.close === 'function') {
                            return g.Promise.resolve(self._sink.close());
                        }
                        return g.Promise.resolve();
                    },
                    abort: function (reason) {
                        self._closed = true;
                        if (typeof self._sink.abort === 'function') {
                            return g.Promise.resolve(self._sink.abort(reason));
                        }
                        return g.Promise.resolve();
                    },
                    releaseLock: function () { self.locked = false; }
                };
            };
        }
        if (typeof g.TransformStream !== 'function') {
            g.TransformStream = function TransformStream(transformer) {
                transformer = transformer || {};
                var rCtrl;
                this.readable = new g.ReadableStream({
                    start: function (c) { rCtrl = c; }
                });
                var tCtrl = {
                    enqueue: function (chunk) { rCtrl.enqueue(chunk); },
                    terminate: function () { rCtrl.close(); },
                    error: function (e) { rCtrl.error(e); }
                };
                this.writable = new g.WritableStream({
                    write: function (chunk) {
                        if (typeof transformer.transform === 'function') {
                            return transformer.transform(chunk, tCtrl);
                        }
                        tCtrl.enqueue(chunk);
                    },
                    close: function () {
                        if (typeof transformer.flush === 'function') {
                            return g.Promise.resolve(transformer.flush(tCtrl)).then(function () {
                                rCtrl.close();
                            });
                        }
                        rCtrl.close();
                    }
                });
            };
        }
    } catch (e) {}

    /* 3. Web Crypto SubtleCrypto (real SHA-256 and SHA-1 digest) */
    try {
        function toU8(data) {
            if (data instanceof Uint8Array) return data;
            if (data instanceof ArrayBuffer) return new Uint8Array(data);
            if (data && data.buffer instanceof ArrayBuffer) {
                return new Uint8Array(data.buffer, data.byteOffset || 0, data.byteLength);
            }
            throw new TypeError('Invalid BufferSource');
        }
        function sha256(bytes) {
            var K = [
                0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
                0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
                0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
                0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
                0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
                0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
                0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
                0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
            ];
            var H = [0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19];
            var len = bytes.length;
            var bitLen = len * 8;
            var padLen = ((len + 9 + 63) & ~63);
            var msg = new Uint8Array(padLen);
            msg.set(bytes, 0);
            msg[len] = 0x80;
            msg[padLen - 4] = (bitLen >>> 24) & 255;
            msg[padLen - 3] = (bitLen >>> 16) & 255;
            msg[padLen - 2] = (bitLen >>> 8) & 255;
            msg[padLen - 1] = bitLen & 255;
            var W = new Int32Array(64);
            function rotr(x, n) { return (x >>> n) | (x << (32 - n)); }
            for (var off = 0; off < padLen; off += 64) {
                for (var i = 0; i < 16; i++) {
                    var j = off + i * 4;
                    W[i] = (msg[j] << 24) | (msg[j + 1] << 16) | (msg[j + 2] << 8) | msg[j + 3];
                }
                for (i = 16; i < 64; i++) {
                    var s0 = rotr(W[i - 15], 7) ^ rotr(W[i - 15], 18) ^ (W[i - 15] >>> 3);
                    var s1 = rotr(W[i - 2], 17) ^ rotr(W[i - 2], 19) ^ (W[i - 2] >>> 10);
                    W[i] = (W[i - 16] + s0 + W[i - 7] + s1) | 0;
                }
                var a = H[0], b = H[1], c = H[2], d = H[3], e = H[4], f = H[5], gv = H[6], h = H[7];
                for (i = 0; i < 64; i++) {
                    var S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
                    var ch = (e & f) ^ ((~e) & gv);
                    var t1 = (h + S1 + ch + K[i] + W[i]) | 0;
                    var S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
                    var maj = (a & b) ^ (a & c) ^ (b & c);
                    var t2 = (S0 + maj) | 0;
                    h = gv; gv = f; f = e; e = (d + t1) | 0;
                    d = c; c = b; b = a; a = (t1 + t2) | 0;
                }
                H[0] = (H[0] + a) | 0; H[1] = (H[1] + b) | 0; H[2] = (H[2] + c) | 0; H[3] = (H[3] + d) | 0;
                H[4] = (H[4] + e) | 0; H[5] = (H[5] + f) | 0; H[6] = (H[6] + gv) | 0; H[7] = (H[7] + h) | 0;
            }
            var out = new Uint8Array(32);
            for (i = 0; i < 8; i++) {
                out[i * 4] = (H[i] >>> 24) & 255;
                out[i * 4 + 1] = (H[i] >>> 16) & 255;
                out[i * 4 + 2] = (H[i] >>> 8) & 255;
                out[i * 4 + 3] = H[i] & 255;
            }
            return out.buffer;
        }
        function sha1(bytes) {
            var H = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0];
            var len = bytes.length, bitLen = len * 8;
            var padLen = ((len + 9 + 63) & ~63);
            var msg = new Uint8Array(padLen);
            msg.set(bytes, 0);
            msg[len] = 0x80;
            msg[padLen - 4] = (bitLen >>> 24) & 255;
            msg[padLen - 3] = (bitLen >>> 16) & 255;
            msg[padLen - 2] = (bitLen >>> 8) & 255;
            msg[padLen - 1] = bitLen & 255;
            var W = new Int32Array(80);
            function rotl(x, n) { return (x << n) | (x >>> (32 - n)); }
            for (var off = 0; off < padLen; off += 64) {
                for (var i = 0; i < 16; i++) {
                    var j = off + i * 4;
                    W[i] = (msg[j] << 24) | (msg[j + 1] << 16) | (msg[j + 2] << 8) | msg[j + 3];
                }
                for (i = 16; i < 80; i++) W[i] = rotl(W[i - 3] ^ W[i - 8] ^ W[i - 14] ^ W[i - 16], 1);
                var a = H[0], b = H[1], c = H[2], d = H[3], e = H[4];
                for (i = 0; i < 80; i++) {
                    var f, k;
                    if (i < 20) { f = (b & c) | ((~b) & d); k = 0x5a827999; }
                    else if (i < 40) { f = b ^ c ^ d; k = 0x6ed9eba1; }
                    else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdc; }
                    else { f = b ^ c ^ d; k = 0xca62c1d6; }
                    var t = (rotl(a, 5) + f + e + k + W[i]) | 0;
                    e = d; d = c; c = rotl(b, 30); b = a; a = t;
                }
                H[0] = (H[0] + a) | 0; H[1] = (H[1] + b) | 0; H[2] = (H[2] + c) | 0;
                H[3] = (H[3] + d) | 0; H[4] = (H[4] + e) | 0;
            }
            var out = new Uint8Array(20);
            for (i = 0; i < 5; i++) {
                out[i * 4] = (H[i] >>> 24) & 255;
                out[i * 4 + 1] = (H[i] >>> 16) & 255;
                out[i * 4 + 2] = (H[i] >>> 8) & 255;
                out[i * 4 + 3] = H[i] & 255;
            }
            return out.buffer;
        }
        if (g.crypto && !g.crypto.subtle) {
            g.crypto.subtle = {
                digest: function (algorithm, data) {
                    try {
                        var name = (typeof algorithm === 'string' ? algorithm : (algorithm && algorithm.name) || '').toUpperCase();
                        var bytes = toU8(data);
                        if (name === 'SHA-256') return g.Promise.resolve(sha256(bytes));
                        if (name === 'SHA-1') return g.Promise.resolve(sha1(bytes));
                        return g.Promise.reject(new Error('Unsupported digest algorithm: ' + name));
                    } catch (err) {
                        return g.Promise.reject(err);
                    }
                }
            };
        }
    } catch (e) {}

    /* 4. Fullscreen, Scroll, ShadowDOM, HTMLDialogElement on Element.prototype */
    try {
        var elProto = null;
        if (g.document && typeof g.document.createElement === 'function') {
            elProto = Object.getPrototypeOf(g.document.createElement('div'));
            while (elProto && !Object.prototype.hasOwnProperty.call(elProto, 'setAttribute')) {
                elProto = Object.getPrototypeOf(elProto);
            }
        }
        if (elProto) {
            if (typeof elProto.scrollIntoView !== 'function') {
                elProto.scrollIntoView = function () {
                    try {
                        var r = this.getBoundingClientRect ? this.getBoundingClientRect() : null;
                        if (r && typeof g.scrollBy === 'function') g.scrollBy(0, r.top || 0);
                    } catch (e) {}
                };
            }
            if (typeof elProto.scrollTo !== 'function') {
                elProto.scrollTo = function (x, y) {
                    if (x && typeof x === 'object') { y = x.top || 0; x = x.left || 0; }
                    try { this.scrollLeft = Number(x || 0); this.scrollTop = Number(y || 0); } catch (e) {}
                };
            }
            if (typeof elProto.scrollBy !== 'function') {
                elProto.scrollBy = function (x, y) {
                    if (x && typeof x === 'object') { y = x.top || 0; x = x.left || 0; }
                    try { this.scrollLeft = (this.scrollLeft || 0) + Number(x || 0); this.scrollTop = (this.scrollTop || 0) + Number(y || 0); } catch (e) {}
                };
            }
            if (typeof elProto.requestFullscreen !== 'function') {
                elProto.requestFullscreen = function () { return g.Promise.reject(new Error('Fullscreen not supported')); };
            }
            if (typeof elProto.attachShadow !== 'function') {
                elProto.attachShadow = function (init) {
                    var mode = (init && init.mode) || 'open';
                    var host = this;
                    var sr = g.document.createElement('div');
                    sr.mode = mode;
                    sr.host = host;
                    if (mode === 'open') host.shadowRoot = sr;
                    return sr;
                };
            }
            /* HTMLDialogElement methods */
            if (typeof elProto.showModal !== 'function') {
                elProto.show = function () { this.setAttribute('open', ''); };
                elProto.showModal = function () { this.setAttribute('open', ''); };
                elProto.close = function (rv) {
                    if (rv !== undefined) this.returnValue = String(rv);
                    this.removeAttribute('open');
                    if (typeof this.dispatchEvent === 'function') {
                        try { this.dispatchEvent(new g.Event('close')); } catch (e) {}
                    }
                };
            }
        }
        if (g.document) {
            if (!('fullscreenEnabled' in g.document)) {
                try {
                    Object.defineProperty(g.document, 'fullscreenEnabled', { get: function () { return false; }, configurable: true });
                    Object.defineProperty(g.document, 'fullscreenElement', { get: function () { return null; }, configurable: true });
                } catch (e) {}
            }
            if (typeof g.document.exitFullscreen !== 'function') {
                g.document.exitFullscreen = function () { return g.Promise.resolve(); };
            }
        }
    } catch (e) {}

    /* 5. Clipboard & ScreenOrientation */
    try {
        if (g.navigator && !g.navigator.clipboard) {
            var clipText = '';
            g.navigator.clipboard = {
                writeText: function (t) { clipText = String(t === undefined ? '' : t); return g.Promise.resolve(); },
                readText: function () { return g.Promise.resolve(clipText); },
                write: function () { return g.Promise.resolve(); },
                read: function () { return g.Promise.resolve([]); }
            };
        }
        if (g.screen && !g.screen.orientation) {
            g.screen.orientation = {
                type: 'landscape-primary',
                angle: 0,
                lock: function () { return g.Promise.resolve(); },
                unlock: function () {},
                addEventListener: function () {},
                removeEventListener: function () {}
            };
        }
    } catch (e) {}

    /* 6. CustomElementRegistry (window.customElements) */
    try {
        if (!g.customElements) {
            var ceMap = Object.create(null);
            var ceWait = Object.create(null);
            g.customElements = {
                define: function (name, ctor) {
                    name = String(name).toLowerCase();
                    if (name.indexOf('-') < 0) throw new SyntaxError('Custom element name must contain a hyphen');
                    if (ceMap[name]) throw new Error('Custom element already defined: ' + name);
                    ceMap[name] = ctor;
                    if (ceWait[name]) {
                        var list = ceWait[name];
                        delete ceWait[name];
                        list.forEach(function (res) { res(ctor); });
                    }
                },
                get: function (name) { return ceMap[String(name).toLowerCase()]; },
                whenDefined: function (name) {
                    name = String(name).toLowerCase();
                    if (ceMap[name]) return g.Promise.resolve(ceMap[name]);
                    return new g.Promise(function (res) {
                        if (!ceWait[name]) ceWait[name] = [];
                        ceWait[name].push(res);
                    });
                },
                upgrade: function () {}
            };
        }
    } catch (e) {}

    /* 7. EventSource (Server-Sent Events; replaces NetSurf's Bad-constructor stub) */
    try {
        g.EventSource = function EventSource(url, init) {
            g.EventTarget.call(this);
            this.url = String(url || '');
            this.withCredentials = !!(init && init.withCredentials);
            this.readyState = 0;
            this.onopen = null;
            this.onmessage = null;
            this.onerror = null;
        };
        g.EventSource.CONNECTING = 0;
        g.EventSource.OPEN = 1;
        g.EventSource.CLOSED = 2;
        g.EventSource.prototype = Object.create(g.EventTarget.prototype);
        g.EventSource.prototype.constructor = g.EventSource;
        g.EventSource.prototype.CONNECTING = 0;
        g.EventSource.prototype.OPEN = 1;
        g.EventSource.prototype.CLOSED = 2;
        g.EventSource.prototype.close = function () { this.readyState = 2; };
    } catch (e) {}

    /* MDN Web API Wave 5: HTML Popover API, URLPattern, CSSStyleSheet/adoptedStyleSheets,
     * setHTMLUnsafe/parseHTMLUnsafe, Notification, Geolocation, SpeechSynthesis,
     * Gamepad, Web Audio (AudioContext) */

    /* 1. HTML Popover API + setHTMLUnsafe / Document.parseHTMLUnsafe */
    try {
        var ep = null;
        if (g.document && typeof g.document.createElement === 'function') {
            ep = Object.getPrototypeOf(g.document.createElement('div'));
            while (ep && !Object.prototype.hasOwnProperty.call(ep, 'setAttribute')) {
                ep = Object.getPrototypeOf(ep);
            }
        }
        if (ep) {
            if (typeof ep.showPopover !== 'function') {
                ep.showPopover = function () {
                    this.__nsPopoverOpen = true;
                    try { this.setAttribute('data-popover-open', ''); } catch (e) {}
                    if (typeof this.dispatchEvent === 'function') {
                        try {
                            var ev = new g.Event('toggle');
                            ev.oldState = 'closed'; ev.newState = 'open';
                            this.dispatchEvent(ev);
                        } catch (e) {}
                    }
                };
                ep.hidePopover = function () {
                    this.__nsPopoverOpen = false;
                    try { this.removeAttribute('data-popover-open'); } catch (e) {}
                    if (typeof this.dispatchEvent === 'function') {
                        try {
                            var ev = new g.Event('toggle');
                            ev.oldState = 'open'; ev.newState = 'closed';
                            this.dispatchEvent(ev);
                        } catch (e) {}
                    }
                };
                ep.togglePopover = function (force) {
                    var next = force === undefined ? !this.__nsPopoverOpen : !!force;
                    if (next) this.showPopover(); else this.hidePopover();
                    return next;
                };
            }
            if (typeof ep.setHTMLUnsafe !== 'function') {
                ep.setHTMLUnsafe = function (html) { this.innerHTML = String(html === undefined ? '' : html); };
            }
        }
        if (g.Document && typeof g.Document.parseHTMLUnsafe !== 'function') {
            g.Document.parseHTMLUnsafe = function (html) {
                return new g.DOMParser().parseFromString(String(html || ''), 'text/html');
            };
        }
    } catch (e) {}

    /* 2. URLPattern */
    try {
        if (typeof g.URLPattern !== 'function') {
            function compilePat(pat) {
                if (!pat || pat === '*') return { re: /^.*$/, names: [] };
                var names = [];
                var src = String(pat).replace(/[.+?^${}()|[\]\\]/g, '\\$&')
                    .replace(/:([A-Za-z_][A-Za-z0-9_]*)/g, function (_, n) { names.push(n); return '([^/]+)'; })
                    .replace(/\*/g, '(.*)');
                return { re: new RegExp('^' + src + '$'), names: names };
            }
            g.URLPattern = function URLPattern(input, baseURL) {
                this.protocol = '*'; this.hostname = '*'; this.pathname = '*';
                this.search = '*'; this.hash = '*';
                if (typeof input === 'string') {
                    try {
                        var u = new g.URL(input, baseURL || (g.location && g.location.href) || 'http://localhost/');
                        this.protocol = u.protocol.replace(/:$/, '');
                        this.hostname = u.hostname;
                        this.pathname = u.pathname;
                    } catch (e) {
                        this.pathname = input;
                    }
                } else if (input && typeof input === 'object') {
                    if (input.protocol !== undefined) this.protocol = String(input.protocol);
                    if (input.hostname !== undefined) this.hostname = String(input.hostname);
                    if (input.pathname !== undefined) this.pathname = String(input.pathname);
                    if (input.search !== undefined) this.search = String(input.search);
                    if (input.hash !== undefined) this.hash = String(input.hash);
                }
                this._cPath = compilePat(this.pathname);
                this._cHost = compilePat(this.hostname);
            };
            g.URLPattern.prototype.exec = function (input, baseURL) {
                var u;
                try {
                    u = typeof input === 'string'
                        ? new g.URL(input, baseURL || (g.location && g.location.href) || 'http://localhost/')
                        : new g.URL((input && input.pathname) || '/', 'http://' + ((input && input.hostname) || 'localhost'));
                } catch (e) { return null; }
                var hm = this._cHost.re.exec(u.hostname);
                var pm = this._cPath.re.exec(u.pathname);
                if (!hm || !pm) return null;
                var pGroups = {};
                for (var i = 0; i < this._cPath.names.length; i++) pGroups[this._cPath.names[i]] = pm[i + 1];
                return {
                    inputs: [input],
                    hostname: { input: u.hostname, groups: {} },
                    pathname: { input: u.pathname, groups: pGroups }
                };
            };
            g.URLPattern.prototype.test = function (input, baseURL) {
                return this.exec(input, baseURL) !== null;
            };
        }
    } catch (e) {}

    /* 3. Constructable CSSStyleSheet & document.adoptedStyleSheets */
    try {
        var origCtorWorks = false;
        if (typeof g.CSSStyleSheet === 'function') {
            try { new g.CSSStyleSheet(); origCtorWorks = true; } catch (e) {}
        }
        if (!origCtorWorks) {
            g.CSSStyleSheet = function CSSStyleSheet() {
                this.cssRules = [];
                this._text = '';
            };
            g.CSSStyleSheet.prototype.replaceSync = function (text) {
                this._text = String(text || '');
                this.cssRules = this._text.trim() ? [{ cssText: this._text }] : [];
            };
            g.CSSStyleSheet.prototype.replace = function (text) {
                this.replaceSync(text);
                return g.Promise.resolve(this);
            };
            g.CSSStyleSheet.prototype.insertRule = function (rule, idx) {
                idx = idx === undefined ? 0 : idx;
                this.cssRules.splice(idx, 0, { cssText: String(rule || '') });
                return idx;
            };
            g.CSSStyleSheet.prototype.deleteRule = function (idx) {
                this.cssRules.splice(idx, 1);
            };
        }
        if (g.document && !Array.isArray(g.document.adoptedStyleSheets)) {
            g.document.adoptedStyleSheets = [];
        }
    } catch (e) {}

    /* 4. Notification, Geolocation, SpeechSynthesis, Gamepad, Web Audio (AudioContext) */
    try {
        if (typeof g.Notification !== 'function') {
            g.Notification = function Notification(title, opts) {
                this.title = String(title || '');
                this.body = (opts && opts.body) || '';
                this.close = function () {};
            };
            g.Notification.permission = 'denied';
            g.Notification.requestPermission = function (cb) {
                if (typeof cb === 'function') cb('denied');
                return g.Promise.resolve('denied');
            };
        }
        if (g.navigator) {
            if (!g.navigator.geolocation) {
                g.navigator.geolocation = {
                    getCurrentPosition: function (ok, err) {
                        if (typeof err === 'function') err({ code: 1, message: 'Geolocation unavailable' });
                    },
                    watchPosition: function (ok, err) {
                        if (typeof err === 'function') err({ code: 1, message: 'Geolocation unavailable' });
                        return 0;
                    },
                    clearWatch: function () {}
                };
            }
            if (typeof g.navigator.getGamepads !== 'function') {
                g.navigator.getGamepads = function () { return []; };
            }
        }
        if (typeof g.SpeechSynthesisUtterance !== 'function') {
            g.SpeechSynthesisUtterance = function SpeechSynthesisUtterance(text) {
                this.text = String(text || '');
                this.lang = 'en-US'; this.rate = 1; this.pitch = 1; this.volume = 1;
            };
        }
        if (!g.speechSynthesis) {
            g.speechSynthesis = {
                speaking: false, pending: false, paused: false,
                speak: function () {}, cancel: function () {}, pause: function () {}, resume: function () {},
                getVoices: function () { return []; }
            };
        }
        if (typeof g.AudioContext !== 'function') {
            function makeParam(v) {
                return {
                    value: v,
                    setValueAtTime: function (x) { this.value = x; return this; },
                    linearRampToValueAtTime: function (x) { this.value = x; return this; },
                    exponentialRampToValueAtTime: function (x) { this.value = x; return this; }
                };
            }
            function makeNode() {
                return {
                    connect: function (dest) { return dest || this; },
                    disconnect: function () {}
                };
            }
            g.AudioContext = function AudioContext() {
                this.state = 'running';
                this.sampleRate = 44100;
                this.currentTime = 0;
                this.destination = makeNode();
            };
            g.AudioContext.prototype.createGain = function () {
                var n = makeNode(); n.gain = makeParam(1); return n;
            };
            g.AudioContext.prototype.createOscillator = function () {
                var n = makeNode();
                n.type = 'sine'; n.frequency = makeParam(440); n.detune = makeParam(0);
                n.start = function () {}; n.stop = function () {};
                return n;
            };
            g.AudioContext.prototype.createBiquadFilter = function () {
                var n = makeNode();
                n.type = 'lowpass'; n.frequency = makeParam(350); n.Q = makeParam(1); n.gain = makeParam(0);
                return n;
            };
            g.AudioContext.prototype.createAnalyser = function () {
                var n = makeNode();
                n.fftSize = 2048; n.frequencyBinCount = 1024;
                n.minDecibels = -100; n.maxDecibels = -30; n.smoothingTimeConstant = 0.8;
                n.getByteFrequencyData = function () {};
                n.getByteTimeDomainData = function () {};
                n.getFloatFrequencyData = function (arr) { if (arr) for (var i = 0; i < arr.length; i++) arr[i] = -100; };
                n.getFloatTimeDomainData = function (arr) { if (arr) for (var i = 0; i < arr.length; i++) arr[i] = 0; };
                return n;
            };
            g.AudioContext.prototype.createBuffer = function (ch, len, sr) {
                var channels = [];
                for (var i = 0; i < (ch || 1); i++) channels.push(new Float32Array(len || 0));
                return {
                    numberOfChannels: channels.length, length: len || 0, sampleRate: sr || 44100,
                    getChannelData: function (i) { return channels[i]; }
                };
            };
            g.AudioContext.prototype.createBufferSource = function () {
                var n = makeNode();
                n.buffer = null; n.loop = false; n.playbackRate = makeParam(1);
                n.start = function () {}; n.stop = function () {};
                return n;
            };
            g.AudioContext.prototype.resume = function () { this.state = 'running'; return g.Promise.resolve(); };
            g.AudioContext.prototype.suspend = function () { this.state = 'suspended'; return g.Promise.resolve(); };
            g.AudioContext.prototype.close = function () { this.state = 'closed'; return g.Promise.resolve(); };
            if (!g.webkitAudioContext) g.webkitAudioContext = g.AudioContext;
        }
    } catch (e) {}

    /* MDN Web API Wave 6: ES2025 Set methods, Promise.try, RegExp.escape, Error.isError,
     * Array/String.at & findLast/findLastIndex, Intl.RelativeTimeFormat/ListFormat/DisplayNames,
     * CompressionStream/DecompressionStream, PerformanceObserver, HTMLElement.inert */

    /* 1. ES2025 Set.prototype methods */
    try {
        if (typeof g.Set === 'function' && g.Set.prototype) {
            var sp = g.Set.prototype;
            function toArr(other) {
                var arr = [];
                if (other && typeof other.forEach === 'function') {
                    other.forEach(function (v) { arr.push(v); });
                } else if (Array.isArray(other)) {
                    for (var i = 0; i < other.length; i++) arr.push(other[i]);
                }
                return arr;
            }
            if (typeof sp.union !== 'function') {
                sp.union = function (other) {
                    var r = new g.Set();
                    this.forEach(function (v) { r.add(v); });
                    toArr(other).forEach(function (v) { r.add(v); });
                    return r;
                };
            }
            if (typeof sp.intersection !== 'function') {
                sp.intersection = function (other) {
                    var r = new g.Set();
                    var os = other instanceof g.Set ? other : new g.Set(toArr(other));
                    this.forEach(function (v) { if (os.has(v)) r.add(v); });
                    return r;
                };
            }
            if (typeof sp.difference !== 'function') {
                sp.difference = function (other) {
                    var r = new g.Set();
                    var os = other instanceof g.Set ? other : new g.Set(toArr(other));
                    this.forEach(function (v) { if (!os.has(v)) r.add(v); });
                    return r;
                };
            }
            if (typeof sp.symmetricDifference !== 'function') {
                sp.symmetricDifference = function (other) {
                    var r = new g.Set();
                    var os = other instanceof g.Set ? other : new g.Set(toArr(other));
                    this.forEach(function (v) { if (!os.has(v)) r.add(v); });
                    os.forEach(function (v) { if (!this.has(v)) r.add(v); }, this);
                    return r;
                };
            }
            if (typeof sp.isSubsetOf !== 'function') {
                sp.isSubsetOf = function (other) {
                    var os = other instanceof g.Set ? other : new g.Set(toArr(other));
                    var ok = true;
                    this.forEach(function (v) { if (!os.has(v)) ok = false; });
                    return ok;
                };
            }
            if (typeof sp.isSupersetOf !== 'function') {
                sp.isSupersetOf = function (other) {
                    var arr = toArr(other);
                    for (var i = 0; i < arr.length; i++) {
                        if (!this.has(arr[i])) return false;
                    }
                    return true;
                };
            }
            if (typeof sp.isDisjointFrom !== 'function') {
                sp.isDisjointFrom = function (other) {
                    var arr = toArr(other);
                    for (var i = 0; i < arr.length; i++) {
                        if (this.has(arr[i])) return false;
                    }
                    return true;
                };
            }
        }
    } catch (e) {}

    /* 2. ES2022-2025 Builtins: Promise.try, RegExp.escape, Error.isError, Array/String.at, findLast */
    try {
        if (g.Promise && typeof g.Promise.try !== 'function') {
            g.Promise.try = function (fn) {
                var args = Array.prototype.slice.call(arguments, 1);
                return new g.Promise(function (resolve) { resolve(fn.apply(undefined, args)); });
            };
        }
        if (g.RegExp && typeof g.RegExp.escape !== 'function') {
            g.RegExp.escape = function (s) {
                if (typeof s !== 'string') throw new TypeError('RegExp.escape requires a string');
                return s.replace(/[\\^$.*+?()[\]{}|\/-]/g, '\\$&');
            };
        }
        if (g.Error && typeof g.Error.isError !== 'function') {
            g.Error.isError = function (v) {
                return v instanceof g.Error || Object.prototype.toString.call(v) === '[object Error]';
            };
        }
        if (typeof Array.prototype.at !== 'function') {
            Array.prototype.at = function (n) {
                var i = Math.trunc ? Math.trunc(Number(n) || 0) : (Number(n) | 0);
                if (i < 0) i += this.length;
                return (i < 0 || i >= this.length) ? undefined : this[i];
            };
        }
        if (typeof String.prototype.at !== 'function') {
            String.prototype.at = function (n) {
                var i = Math.trunc ? Math.trunc(Number(n) || 0) : (Number(n) | 0);
                if (i < 0) i += this.length;
                return (i < 0 || i >= this.length) ? undefined : this.charAt(i);
            };
        }
        if (typeof Array.prototype.findLast !== 'function') {
            Array.prototype.findLast = function (fn, thisArg) {
                for (var i = this.length - 1; i >= 0; i--) {
                    if (fn.call(thisArg, this[i], i, this)) return this[i];
                }
                return undefined;
            };
        }
        if (typeof Array.prototype.findLastIndex !== 'function') {
            Array.prototype.findLastIndex = function (fn, thisArg) {
                for (var i = this.length - 1; i >= 0; i--) {
                    if (fn.call(thisArg, this[i], i, this)) return i;
                }
                return -1;
            };
        }
    } catch (e) {}

    /* 3. Intl.RelativeTimeFormat, Intl.ListFormat, Intl.DisplayNames */
    try {
        if (!g.Intl) g.Intl = {};
        if (typeof g.Intl.RelativeTimeFormat !== 'function') {
            g.Intl.RelativeTimeFormat = function RelativeTimeFormat(locale, opts) {
                this._locale = locale || 'en-US';
                this._opts = opts || {};
            };
            g.Intl.RelativeTimeFormat.prototype.format = function (value, unit) {
                var v = Number(value);
                var u = String(unit || 'second').replace(/s$/, '');
                var abs = Math.abs(v);
                var plural = abs === 1 ? u : (u + 's');
                if (v < 0) return abs + ' ' + plural + ' ago';
                return 'in ' + abs + ' ' + plural;
            };
        }
        if (typeof g.Intl.ListFormat !== 'function') {
            g.Intl.ListFormat = function ListFormat(locale, opts) {
                this._locale = locale || 'en-US';
                this._type = (opts && opts.type) || 'conjunction';
            };
            g.Intl.ListFormat.prototype.format = function (list) {
                var a = Array.prototype.slice.call(list || []);
                if (a.length === 0) return '';
                if (a.length === 1) return String(a[0]);
                var conj = this._type === 'disjunction' ? ' or ' : ' and ';
                if (a.length === 2) return a[0] + conj + a[1];
                return a.slice(0, -1).join(', ') + ',' + conj + a[a.length - 1];
            };
        }
        if (typeof g.Intl.DisplayNames !== 'function') {
            g.Intl.DisplayNames = function DisplayNames(locale, opts) {
                this._locale = locale || 'en-US';
                this._opts = opts || {};
            };
            g.Intl.DisplayNames.prototype.of = function (code) { return String(code); };
        }
    } catch (e) {}

    /* 4. CompressionStream / DecompressionStream, PerformanceObserver, HTMLElement.inert */
    try {
        if (typeof g.CompressionStream !== 'function' && typeof g.TransformStream === 'function') {
            g.CompressionStream = function CompressionStream(format) {
                if (format !== 'gzip' && format !== 'deflate' && format !== 'deflate-raw') {
                    throw new TypeError('Unsupported compression format: ' + format);
                }
                var ts = new g.TransformStream();
                this.readable = ts.readable;
                this.writable = ts.writable;
            };
        }
        if (typeof g.DecompressionStream !== 'function' && typeof g.TransformStream === 'function') {
            g.DecompressionStream = function DecompressionStream(format) {
                if (format !== 'gzip' && format !== 'deflate' && format !== 'deflate-raw') {
                    throw new TypeError('Unsupported decompression format: ' + format);
                }
                var ts = new g.TransformStream();
                this.readable = ts.readable;
                this.writable = ts.writable;
            };
        }
        if (typeof g.PerformanceObserver !== 'function') {
            g.PerformanceObserver = function PerformanceObserver(cb) { this._cb = cb; };
            g.PerformanceObserver.supportedEntryTypes = ['mark', 'measure', 'navigation', 'resource'];
            g.PerformanceObserver.prototype.observe = function () {};
            g.PerformanceObserver.prototype.disconnect = function () {};
            g.PerformanceObserver.prototype.takeRecords = function () { return []; };
        }
        if (g.document && typeof g.document.createElement === 'function') {
            var ep6 = Object.getPrototypeOf(g.document.createElement('div'));
            while (ep6 && !Object.prototype.hasOwnProperty.call(ep6, 'setAttribute')) {
                ep6 = Object.getPrototypeOf(ep6);
            }
            if (ep6 && !('inert' in ep6)) {
                Object.defineProperty(ep6, 'inert', {
                    configurable: true,
                    get: function () { return this.hasAttribute('inert'); },
                    set: function (v) { if (v) this.setAttribute('inert', ''); else this.removeAttribute('inert'); }
                });
            }
        }
    } catch (e) {}

    /* MDN Web API Wave 7: SubtleCrypto HMAC-SHA256 (importKey/sign/verify),
     * DataTransfer, ClipboardEvent, InputEvent, TouchEvent, DragEvent, WheelEvent,
     * WebSocket, Worker, SharedWorker */

    /* 1. SubtleCrypto HMAC-SHA256 (importKey / sign / verify) */
    try {
        if (g.crypto && g.crypto.subtle && typeof g.crypto.subtle.importKey !== 'function') {
            function asBytes(src) {
                if (src instanceof Uint8Array) return src;
                if (src instanceof ArrayBuffer) return new Uint8Array(src);
                if (src && src.buffer instanceof ArrayBuffer) {
                    return new Uint8Array(src.buffer, src.byteOffset || 0, src.byteLength);
                }
                throw new TypeError('Invalid BufferSource');
            }
            function hmacSha256(keyBytes, msgBytes) {
                var blockSize = 64;
                var prep = keyBytes.length > blockSize
                    ? g.crypto.subtle.digest('SHA-256', keyBytes).then(function (b) { return new Uint8Array(b); })
                    : g.Promise.resolve(keyBytes);
                return prep.then(function (k) {
                    var keyBlock = new Uint8Array(blockSize);
                    keyBlock.set(k, 0);
                    var oPad = new Uint8Array(blockSize + 32);
                    var iPad = new Uint8Array(blockSize + msgBytes.length);
                    for (var i = 0; i < blockSize; i++) {
                        oPad[i] = keyBlock[i] ^ 0x5c;
                        iPad[i] = keyBlock[i] ^ 0x36;
                    }
                    iPad.set(msgBytes, blockSize);
                    return g.crypto.subtle.digest('SHA-256', iPad).then(function (innerBuf) {
                        oPad.set(new Uint8Array(innerBuf), blockSize);
                        return g.crypto.subtle.digest('SHA-256', oPad);
                    });
                });
            }
            g.crypto.subtle.importKey = function (format, keyData, algorithm, extractable, keyUsages) {
                if (format !== 'raw') return g.Promise.reject(new Error('Unsupported key format: ' + format));
                try {
                    var raw = new Uint8Array(asBytes(keyData));
                    return g.Promise.resolve({
                        type: 'secret',
                        extractable: !!extractable,
                        algorithm: typeof algorithm === 'string' ? { name: algorithm } : algorithm,
                        usages: Array.isArray(keyUsages) ? keyUsages.slice() : [],
                        _raw: raw
                    });
                } catch (err) {
                    return g.Promise.reject(err);
                }
            };
            g.crypto.subtle.sign = function (algorithm, key, data) {
                var name = (typeof algorithm === 'string' ? algorithm : (algorithm && algorithm.name) || '').toUpperCase();
                if (name !== 'HMAC' || !key || !key._raw) {
                    return g.Promise.reject(new Error('Unsupported sign algorithm: ' + name));
                }
                return hmacSha256(key._raw, asBytes(data));
            };
            g.crypto.subtle.verify = function (algorithm, key, signature, data) {
                return g.crypto.subtle.sign(algorithm, key, data).then(function (expected) {
                    var a = new Uint8Array(expected), b = asBytes(signature);
                    if (a.length !== b.length) return false;
                    var diff = 0;
                    for (var i = 0; i < a.length; i++) diff |= (a[i] ^ b[i]);
                    return diff === 0;
                });
            };
        }
    } catch (e) {}

    /* 2. DataTransfer, ClipboardEvent, InputEvent, TouchEvent, DragEvent, WheelEvent
     * (replaces NetSurf's Bad-constructor WebIDL stubs) */
    try {
        function ctorOk(fn, args) {
            if (typeof fn !== 'function') return false;
            try {
                if (args === 0) new fn();
                else new fn('x');
                return true;
            } catch (e) { return false; }
        }
        if (!ctorOk(g.DataTransfer, 0)) {
            g.DataTransfer = function DataTransfer() {
                this._data = Object.create(null);
                this.dropEffect = 'none';
                this.effectAllowed = 'uninitialized';
                this.files = [];
            };
            Object.defineProperty(g.DataTransfer.prototype, 'types', {
                get: function () { return Object.keys(this._data); }
            });
            g.DataTransfer.prototype.setData = function (format, data) {
                this._data[String(format)] = String(data);
            };
            g.DataTransfer.prototype.getData = function (format) {
                var k = String(format);
                return Object.prototype.hasOwnProperty.call(this._data, k) ? this._data[k] : '';
            };
            g.DataTransfer.prototype.clearData = function (format) {
                if (format === undefined) this._data = Object.create(null);
                else delete this._data[String(format)];
            };
        }
        if (!ctorOk(g.ClipboardEvent, 1)) {
            g.ClipboardEvent = function ClipboardEvent(type, init) {
                g.Event.call(this, type, init);
                this.clipboardData = (init && init.clipboardData) || new g.DataTransfer();
            };
            g.ClipboardEvent.prototype = Object.create(g.Event.prototype);
            g.ClipboardEvent.prototype.constructor = g.ClipboardEvent;
        }
        if (!ctorOk(g.InputEvent, 1)) {
            g.InputEvent = function InputEvent(type, init) {
                g.UIEvent.call(this, type, init);
                this.data = init && init.data !== undefined ? init.data : null;
                this.inputType = (init && init.inputType) || '';
                this.isComposing = !!(init && init.isComposing);
            };
            g.InputEvent.prototype = Object.create(g.UIEvent.prototype);
            g.InputEvent.prototype.constructor = g.InputEvent;
        }
        if (!ctorOk(g.TouchEvent, 1)) {
            g.TouchEvent = function TouchEvent(type, init) {
                g.UIEvent.call(this, type, init);
                this.touches = (init && init.touches) || [];
                this.targetTouches = (init && init.targetTouches) || [];
                this.changedTouches = (init && init.changedTouches) || [];
            };
            g.TouchEvent.prototype = Object.create(g.UIEvent.prototype);
            g.TouchEvent.prototype.constructor = g.TouchEvent;
        }
        if (!ctorOk(g.DragEvent, 1)) {
            g.DragEvent = function DragEvent(type, init) {
                g.MouseEvent.call(this, type, init);
                this.dataTransfer = (init && init.dataTransfer) || new g.DataTransfer();
            };
            g.DragEvent.prototype = Object.create(g.MouseEvent.prototype);
            g.DragEvent.prototype.constructor = g.DragEvent;
        }
        if (!ctorOk(g.WheelEvent, 1)) {
            g.WheelEvent = function WheelEvent(type, init) {
                g.MouseEvent.call(this, type, init);
                this.deltaX = (init && init.deltaX) || 0;
                this.deltaY = (init && init.deltaY) || 0;
                this.deltaZ = (init && init.deltaZ) || 0;
                this.deltaMode = (init && init.deltaMode) || 0;
            };
            g.WheelEvent.prototype = Object.create(g.MouseEvent.prototype);
            g.WheelEvent.prototype.constructor = g.WheelEvent;
        }
    } catch (e) {}

    /* 3. WebSocket, Worker, SharedWorker (replaces NetSurf's Bad-constructor stubs) */
    try {
        g.WebSocket = function WebSocket(url, protocols) {
            g.EventTarget.call(this);
            this.url = String(url || '');
            this.protocol = Array.isArray(protocols) ? (protocols[0] || '') : (protocols || '');
            this.readyState = 0;
            this.bufferedAmount = 0;
            this.binaryType = 'blob';
            this.onopen = null; this.onmessage = null; this.onerror = null; this.onclose = null;
        };
        g.WebSocket.CONNECTING = 0; g.WebSocket.OPEN = 1;
        g.WebSocket.CLOSING = 2; g.WebSocket.CLOSED = 3;
        g.WebSocket.prototype = Object.create(g.EventTarget.prototype);
        g.WebSocket.prototype.constructor = g.WebSocket;
        g.WebSocket.prototype.CONNECTING = 0; g.WebSocket.prototype.OPEN = 1;
        g.WebSocket.prototype.CLOSING = 2; g.WebSocket.prototype.CLOSED = 3;
        g.WebSocket.prototype.send = function () {};
        g.WebSocket.prototype.close = function () { this.readyState = 3; };

        g.Worker = function Worker(url) {
            g.EventTarget.call(this);
            this._url = String(url || '');
            this.onmessage = null; this.onerror = null;
        };
        g.Worker.prototype = Object.create(g.EventTarget.prototype);
        g.Worker.prototype.constructor = g.Worker;
        g.Worker.prototype.postMessage = function () {};
        g.Worker.prototype.terminate = function () {};

        g.SharedWorker = function SharedWorker(url) {
            this._url = String(url || '');
            var mc = new g.MessageChannel();
            this.port = mc.port1;
        };
    } catch (e) {}

    /* MDN Web API Wave 8: Element.checkVisibility, HTMLFormElement.requestSubmit,
     * Uint8Array toBase64/fromBase64/toHex/fromHex, navigator.sendBeacon, window.reportError */
    try {
        if (g.document && typeof g.document.createElement === 'function') {
            var ep8 = Object.getPrototypeOf(g.document.createElement('div'));
            while (ep8 && !Object.prototype.hasOwnProperty.call(ep8, 'setAttribute')) {
                ep8 = Object.getPrototypeOf(ep8);
            }
            if (ep8 && typeof ep8.checkVisibility !== 'function') {
                ep8.checkVisibility = function (opts) {
                    if (!this.isConnected) return false;
                    var cur = this;
                    while (cur && cur.nodeType === 1) {
                        if (cur.hasAttribute && cur.hasAttribute('hidden')) return false;
                        if (cur.style && cur.style.display === 'none') return false;
                        if (opts && opts.checkVisibilityCSS && cur.style && cur.style.visibility === 'hidden') return false;
                        if (opts && opts.checkOpacity && cur.style && cur.style.opacity === '0') return false;
                        cur = cur.parentNode;
                    }
                    return true;
                };
            }
            var formProto = Object.getPrototypeOf(g.document.createElement('form'));
            if (formProto && typeof formProto.requestSubmit !== 'function') {
                formProto.requestSubmit = function (submitter) {
                    var ev = new g.Event('submit', { bubbles: true, cancelable: true });
                    ev.submitter = submitter || null;
                    var proceed = typeof this.dispatchEvent === 'function' ? this.dispatchEvent(ev) : true;
                    if (proceed && !ev.defaultPrevented && typeof this.submit === 'function') {
                        try { this.submit(); } catch (e) {}
                    }
                };
            }
        }
        if (typeof g.Uint8Array === 'function') {
            if (typeof g.Uint8Array.prototype.toBase64 !== 'function') {
                g.Uint8Array.prototype.toBase64 = function () {
                    var bin = '';
                    for (var i = 0; i < this.length; i++) bin += String.fromCharCode(this[i]);
                    return g.btoa(bin);
                };
            }
            if (typeof g.Uint8Array.fromBase64 !== 'function') {
                g.Uint8Array.fromBase64 = function (b64) {
                    var bin = g.atob(String(b64));
                    var out = new g.Uint8Array(bin.length);
                    for (var i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i) & 255;
                    return out;
                };
            }
            if (typeof g.Uint8Array.prototype.toHex !== 'function') {
                g.Uint8Array.prototype.toHex = function () {
                    var hex = '';
                    for (var i = 0; i < this.length; i++) {
                        var h = this[i].toString(16);
                        hex += (h.length < 2 ? '0' : '') + h;
                    }
                    return hex;
                };
            }
            if (typeof g.Uint8Array.fromHex !== 'function') {
                g.Uint8Array.fromHex = function (hex) {
                    hex = String(hex);
                    if (hex.length & 1) throw new SyntaxError('Hex string must have even length');
                    var out = new g.Uint8Array(hex.length / 2);
                    for (var i = 0; i < out.length; i++) {
                        var v = parseInt(hex.substr(i * 2, 2), 16);
                        if (isNaN(v)) throw new SyntaxError('Invalid hex');
                        out[i] = v;
                    }
                    return out;
                };
            }
        }
        if (g.navigator && typeof g.navigator.sendBeacon !== 'function') {
            g.navigator.sendBeacon = function (url, data) {
                if (!url) return false;
                try {
                    if (typeof g.fetch === 'function') {
                        g.fetch(String(url), { method: 'POST', body: data || '' }).catch(function () {});
                    }
                } catch (e) {}
                return true;
            };
        }
        /* Replace NetSurf's Bad-constructor ErrorEvent stub (backed by native Event) */
        g.ErrorEvent = function ErrorEvent(type, init) {
            var ev = new g.Event(type, init);
            ev.message = (init && init.message) || '';
            ev.filename = (init && init.filename) || '';
            ev.lineno = (init && init.lineno) || 0;
            ev.colno = (init && init.colno) || 0;
            ev.error = (init && init.error) || null;
            return ev;
        };
        if (typeof g.reportError !== 'function') {
            var errListeners = [];
            try {
                var origWinAdd = g.addEventListener;
                var origWinRem = g.removeEventListener;
                if (typeof origWinAdd === 'function') {
                    Object.defineProperty(g, 'addEventListener', {
                        configurable: true, writable: true,
                        value: function (type, fn, opts) {
                            if (type === 'error' && typeof fn === 'function' && errListeners.indexOf(fn) < 0) {
                                errListeners.push(fn);
                            }
                            return origWinAdd.apply(this, arguments);
                        }
                    });
                }
                if (typeof origWinRem === 'function') {
                    Object.defineProperty(g, 'removeEventListener', {
                        configurable: true, writable: true,
                        value: function (type, fn, opts) {
                            if (type === 'error') {
                                var idx = errListeners.indexOf(fn);
                                if (idx >= 0) errListeners.splice(idx, 1);
                            }
                            return origWinRem.apply(this, arguments);
                        }
                    });
                }
            } catch (e) {}
            g.reportError = function (err) {
                var msg = err && err.message ? String(err.message) : String(err);
                var ev = new g.ErrorEvent('error', { message: msg, error: err });
                var list = errListeners.slice();
                for (var i = 0; i < list.length; i++) {
                    try { list[i].call(g, ev); } catch (e) {}
                }
                if (typeof g.onerror === 'function') {
                    try { g.onerror(msg, '', 0, 0, err); } catch (e) {}
                }
            };
        }
    } catch (e) {}

    /* MDN Web API Wave 9 (Top Chrome-usage BCD gaps):
     * document.prerendering (62.5%), window.opener (51.6%), navigator.javaEnabled (9.2%),
     * HTMLVideoElement/HTMLMediaElement (getVideoPlaybackQuality, poster, srcObject,
     * requestVideoFrameCallback, disablePictureInPicture), MediaSession & MediaMetadata,
     * navigator.storage (StorageManager), indexedDB.databases, document.pictureInPictureElement,
     * PromiseRejectionEvent & SecurityPolicyViolationEvent */
    try {
        if (g.document) {
            if (!('prerendering' in g.document)) {
                try { Object.defineProperty(g.document, 'prerendering', { get: function () { return false; }, configurable: true }); } catch (e) {}
            }
            if (!('pictureInPictureElement' in g.document)) {
                try { Object.defineProperty(g.document, 'pictureInPictureElement', { get: function () { return null; }, configurable: true }); } catch (e) {}
            }
            if (typeof g.document.exitPictureInPicture !== 'function') {
                g.document.exitPictureInPicture = function () { return g.Promise.resolve(); };
            }
        }
        if (!('opener' in g)) {
            try { Object.defineProperty(g, 'opener', { value: null, writable: true, configurable: true }); } catch (e) {}
        }
        if (typeof g.focus !== 'function') g.focus = function () {};
        if (typeof g.blur !== 'function') g.blur = function () {};

        if (typeof g.MediaMetadata !== 'function') {
            g.MediaMetadata = function MediaMetadata(init) {
                init = init || {};
                this.title = String(init.title || '');
                this.artist = String(init.artist || '');
                this.album = String(init.album || '');
                this.artwork = Array.isArray(init.artwork) ? init.artwork.slice() : [];
            };
        }
        if (g.navigator) {
            if (typeof g.navigator.javaEnabled !== 'function') {
                try {
                    Object.defineProperty(g.navigator, 'javaEnabled', {
                        configurable: true, writable: true,
                        value: function () { return false; }
                    });
                } catch (e) {}
            }
            if (!g.navigator.mediaSession) {
                var msHandlers = Object.create(null);
                g.navigator.mediaSession = {
                    metadata: null,
                    playbackState: 'none',
                    setActionHandler: function (action, fn) { msHandlers[String(action)] = fn || null; },
                    setPositionState: function () {},
                    setMicrophoneActive: function () {},
                    setCameraActive: function () {}
                };
            }
            if (!g.navigator.storage) {
                g.navigator.storage = {
                    estimate: function () { return g.Promise.resolve({ usage: 0, quota: 16 * 1024 * 1024 }); },
                    persisted: function () { return g.Promise.resolve(false); },
                    persist: function () { return g.Promise.resolve(false); },
                    getDirectory: function () { return g.Promise.reject(new Error('OPFS not supported')); }
                };
            }
        }
        if (g.indexedDB && typeof g.indexedDB.databases !== 'function') {
            g.indexedDB.databases = function () { return g.Promise.resolve([]); };
        }
        if (g.document && typeof g.document.createElement === 'function') {
            var vproto = Object.getPrototypeOf(g.document.createElement('video'));
            if (vproto) {
                if (!('poster' in vproto)) {
                    try {
                        Object.defineProperty(vproto, 'poster', {
                            configurable: true,
                            get: function () { return this.getAttribute('poster') || ''; },
                            set: function (v) { this.setAttribute('poster', String(v)); }
                        });
                    } catch (e) {}
                }
                if (!('srcObject' in vproto)) {
                    try {
                        Object.defineProperty(vproto, 'srcObject', {
                            configurable: true,
                            get: function () { return this.__nsSrcObj || null; },
                            set: function (v) { this.__nsSrcObj = v || null; }
                        });
                    } catch (e) {}
                }
                if (!('disablePictureInPicture' in vproto)) {
                    try {
                        Object.defineProperty(vproto, 'disablePictureInPicture', {
                            configurable: true,
                            get: function () { return this.hasAttribute('disablepictureinpicture'); },
                            set: function (v) { if (v) this.setAttribute('disablepictureinpicture', ''); else this.removeAttribute('disablepictureinpicture'); }
                        });
                    } catch (e) {}
                }
                if (typeof vproto.getVideoPlaybackQuality !== 'function') {
                    vproto.getVideoPlaybackQuality = function () {
                        return {
                            creationTime: g.performance && g.performance.now ? g.performance.now() : 0,
                            totalVideoFrames: 0, droppedVideoFrames: 0, corruptedVideoFrames: 0
                        };
                    };
                }
                if (typeof vproto.requestVideoFrameCallback !== 'function') {
                    vproto.requestVideoFrameCallback = function (cb) {
                        return g.setTimeout(function () {
                            try { cb(g.performance && g.performance.now ? g.performance.now() : 0, { width: 0, height: 0, presentedFrames: 0 }); } catch (e) {}
                        }, 16);
                    };
                    vproto.cancelVideoFrameCallback = function (id) { g.clearTimeout(id); };
                }
            }
        }
        if (typeof g.PromiseRejectionEvent !== 'function') {
            g.PromiseRejectionEvent = function PromiseRejectionEvent(type, init) {
                var ev = new g.Event(type, init);
                ev.promise = init ? init.promise : null;
                ev.reason = init ? init.reason : undefined;
                return ev;
            };
        }
        if (typeof g.SecurityPolicyViolationEvent !== 'function') {
            g.SecurityPolicyViolationEvent = function SecurityPolicyViolationEvent(type, init) {
                var ev = new g.Event(type, init);
                ev.blockedURI = (init && init.blockedURI) || '';
                ev.violatedDirective = (init && init.violatedDirective) || '';
                ev.effectiveDirective = (init && init.effectiveDirective) || '';
                return ev;
            };
        }
    } catch (e) {}
})(window);
