/*
 * Generics for Duktape binding in NetSurf
 *
 * The result of this *MUST* be setting a NetSurf object only.
 *
 * That object will then be absorbed into the global object as a hidden
 * object which is used by the rest of the bindings.
 */

var NetSurf = {
    /* The make-proxy call for list-type objects */
    makeListProxy: function(inner) {
	return new Proxy(inner, {
	    has: function(target, key) {
		if (typeof key == 'number' || (typeof key == 'string' && /^(0|[1-9]\d*)$/.test(key))) {
		    return (key >= 0) && (key < target.length);
		} else {
		    return key in target;
		}
	    },
	    get: function(target, key) {
		if (typeof key == 'number' || (typeof key == 'string' && /^(0|[1-9]\d*)$/.test(key))) {
		    return target.item(key);
		} else {
		    return target[key];
		}
	    },
	});
    },
    /* Live Document proxy for HTML named property access (document[formName][elName], document[imgName]) */
    makeDocumentProxy: function(inner) {
	if (inner.__nsDocProxy) return inner.__nsDocProxy;
	function buildMap(root, tags, multi) {
	    var map = Object.create(null);
	    for (var ti = 0; ti < tags.length; ti++) {
		var list = root.getElementsByTagName(tags[ti]);
		for (var i = 0; i < list.length; i++) {
		    var c = list[i];
		    if (!c || !c.getAttribute) continue;
		    var n = c.getAttribute('name');
		    if (n) {
			if (!(n in map)) {
			    map[n] = c;
			} else if (multi) {
			    if (Array.isArray(map[n])) {
				map[n].push(c);
			    } else {
				map[n] = [map[n], c];
			    }
			}
		    }
		    var id = c.getAttribute('id');
		    if (id && !(id in map)) map[id] = c;
		}
	    }
	    return map;
	}
	var docFormsMap = null;
	var docImgsMap = null;
	function lookupDocForm(t, k) {
	    if (docFormsMap && (k in docFormsMap)) return docFormsMap[k];
	    docFormsMap = buildMap(t, ['form'], false);
	    return docFormsMap[k];
	}
	function lookupDocImg(t, k) {
	    if (docImgsMap && (k in docImgsMap)) return docImgsMap[k];
	    docImgsMap = buildMap(t, ['img'], false);
	    return docImgsMap[k];
	}
	function wrapSelectEl(sel) {
	    if (!sel || sel.nodeType !== 1 || !sel.tagName || String(sel.tagName).toUpperCase() !== 'SELECT') return sel;
	    if (sel.__nsSelectProxy) return sel.__nsSelectProxy;
	    var sp = new Proxy(sel, {
		has: function(t, k) {
		    if (typeof k === 'number' || (typeof k === 'string' && /^(0|[1-9]\d*)$/.test(k))) {
			var opts = t.options;
			return opts ? (Number(k) < opts.length) : false;
		    }
		    return k in t;
		},
		get: function(t, k) {
		    if (typeof k === 'number' || (typeof k === 'string' && /^(0|[1-9]\d*)$/.test(k))) {
			var opts = t.options;
			return opts ? opts[Number(k)] : undefined;
		    }
		    var v = t[k];
		    return typeof v === 'function' ? v.bind(t) : v;
		},
		set: function(t, k, v) { t[k] = v; return true; }
	    });
	    sel.__nsSelectProxy = sp;
	    return sp;
	}
	function wrapNamedEl(el) {
	    if (!el || el.nodeType !== 1) return el;
	    if (el.__nsNamedProxy) return el.__nsNamedProxy;
	    var elMap = null;
	    function lookupEl(t, k) {
		if (elMap && (k in elMap)) return wrapSelectEl(elMap[k]);
		elMap = buildMap(t, ['*'], true);
		if (k in elMap) return wrapSelectEl(elMap[k]);
		/* Fallback for foster-parented <img> elements from legacy <table><form> HTML */
		return lookupDocImg(inner, k);
	    }
	    var ep = new Proxy(el, {
		has: function(t, k) {
		    if (k in t) return true;
		    if (typeof k === 'string' && k.charCodeAt(0) !== 255) {
			return lookupEl(t, k) !== undefined;
		    }
		    return false;
		},
		get: function(t, k) {
		    if (k in t) {
			var v = t[k];
			return typeof v === 'function' ? v.bind(t) : wrapSelectEl(v);
		    }
		    if (typeof k === 'string' && k.charCodeAt(0) !== 255) {
			return lookupEl(t, k);
		    }
		    return undefined;
		},
		set: function(t, k, v) { t[k] = v; return true; }
	    });
	    el.__nsNamedProxy = ep;
	    return ep;
	}
	var p = new Proxy(inner, {
	    has: function(t, k) {
		if (k in t) return true;
		if (typeof k === 'string' && k.charCodeAt(0) !== 255) {
		    return lookupDocForm(t, k) !== undefined || lookupDocImg(t, k) !== undefined;
		}
		return false;
	    },
	    get: function(t, k) {
		if (k in t) {
		    var v = t[k];
		    return typeof v === 'function' ? v.bind(t) : v;
		}
		if (typeof k === 'string' && k.charCodeAt(0) !== 255) {
		    var f = lookupDocForm(t, k);
		    if (f) return wrapNamedEl(f);
		    return lookupDocImg(t, k);
		}
		return undefined;
	    },
	    set: function(t, k, v) { t[k] = v; return true; }
	});
	inner.__nsDocProxy = p;
	return p;
    },
    /* The make-proxy call for nodemap-type objects */
    makeNodeMapProxy: function(inner) {
	return new Proxy(inner, {
	    has: function(target, key) {
		if (typeof key == 'number' || (typeof key == 'string' && /^(0|[1-9]\d*)$/.test(key))) {
		    return (key >= 0) && (key < target.length);
		} else {
		    return target.getNamedItem(key) || (key in target);
		}
	    },
	    get: function(target, key) {
		if (typeof key == 'number' || (typeof key == 'string' && /^(0|[1-9]\d*)$/.test(key))) {
		    return target.item(key);
		} else {
		    var attr = target.getNamedItem(key);
		    if (attr) {
			return attr;
		    }
		    return target[key];
		}
	    },
	});
    },
    consoleFormatter: function Formatter() {

	if (arguments.length == 0) {
	    return new Array("");
	} else if (arguments.length == 1) {
	    return new Array(arguments[0].toString());
	}

	const target = arguments[0];
	const current = arguments[1];

	if (typeof target !== "string") {
	    return Array.from(arguments);
	}

	const offset = target.search("%");

	if (offset == -1 || offset >= (target.length - 1)) {
	    // We've a string, but the % either doesn't exist or is
	    // at the end of it, so give up
	    return Array.from(arguments);
	}

	const specifier = target[offset + 1];

	var converted = undefined;

	if (specifier === 's') {
	    // Stringification
	    converted = current.toString();
	} else if (specifier === 'd' || specifier === 'i') {
	    converted = parseInt(current, 10).toString();
	} else if (specifier === 'f') {
	    converted = parseFloat(current).toString();
	} else if (specifier === 'o') {
	    // TODO: Objectification?
	    converted = current.toString();
	} else if (specifier === 'O') {
	    // TODO: JSONification
	    converted = current.toString();
	}

	var result = new Array();

	if (converted !== undefined) {
	    // We converted it, so we need to absorb the formatted thing
	    // and move on
	    var newtarget = "";
	    if (offset > 0) {
		newtarget = target.substring(0, offset);
	    }
	    newtarget = newtarget + converted;
	    if (offset < target.length - 2) {
		newtarget = newtarget + target.substring(offset + 2, target.length);
	    }
	    result.push(newtarget);
	} else {
	    // Undefined, so we drop this argument and move on
	    result.push(target);
	}

	var i;
	for (i = 2; i < arguments.length; i++) {
	    result.push(arguments[i]);
	}

	if (result[0].search("%") == -1) {
	    return result;
	}

	if (result.length === 1) {
	    return result;
	}

	return Formatter.apply(result);
    }
};
