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
