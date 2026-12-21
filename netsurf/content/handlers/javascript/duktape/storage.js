/* Origin-scoped stores for 3DS. The native bridge enforces origin and
 * generation checks. Never report a durable transaction before its write. */
;(function (g) {
    'use strict';
    var storage = g.__nsStorage;
    if (typeof storage !== 'function') return;
    try { delete g.__nsStorage; } catch (ignore) {}
    var own = Object.prototype.hasOwnProperty;
    function expose(key,value) {
        try { Object.defineProperty(g,key,{value:value,configurable:true,enumerable:true}); }
        catch (ignore) {}
    }
    function error(name) { var e = new Error(name); e.name = name; return e; }
    function load(db) {
        var raw = storage(db);
        if (typeof raw !== 'string') throw error('SecurityError');
        return raw;
    }
    function save(db, value, original) {
        if (!storage(db, value, original)) throw error('QuotaExceededError');
    }
    function dict() { return Object.create(null); }
    function keys(data) { return Object.keys(data).map(function (k) { return k.slice(1); }); }
    function names(data) {
        var a = keys(data).sort();
        a.contains = function (v) { return a.indexOf(String(v)) >= 0; };
        a.item = function (i) { return a[i] === undefined ? null : a[i]; };
        return a;
    }
    function storageArea(local) {
        var session = '';
        function raw() { return local ? load(false) : session; }
        function read() { return JSON.parse(raw() || '{}'); }
        function change(key, value) {
            var before = raw(), data = JSON.parse(before || '{}');
            if (key === null) data = dict();
            else if (value === null) delete data['$'+key];
            else data['$'+key] = value;
            var after = JSON.stringify(data);
            if (after === before) return;
            if (local) save(false, after, before);
            else session = after;
        }
        var api = {
            key:function (i) { var a = keys(read()); return a[i] === undefined ? null : a[i]; },
            getItem:function (k) {
                var obj = read(), key = '$'+String(k);
                return own.call(obj,key) ? obj[key] : null;
            },
            setItem:function (k,v) { change(String(k),String(v)); },
            removeItem:function (k) { change(String(k),null); },
            clear:function () { change(null,null); }
        };
        Object.defineProperty(api,'length',{get:function () { return keys(read()).length; }});
        return typeof Proxy !== 'function' ? api : new Proxy(api,{
            get:function (target,key) {
                if (key in target || typeof key !== 'string') return target[key];
                var value = target.getItem(key);
                return value === null ? undefined : value;
            },
            set:function (target,key,value) { target.setItem(key,value); return true; },
            deleteProperty:function (target,key) { target.removeItem(key); return true; },
            has:function (target,key) { return key in target || target.getItem(key) !== null; }
        });
    }
    expose('localStorage',storageArea(true));
    expose('sessionStorage',storageArea(false));

    function events(obj) {
        var listeners = dict();
        obj.addEventListener = function (type,fn) {
            var list = listeners[type] || (listeners[type]=[]);
            if (list.indexOf(fn)<0) list.push(fn);
        };
        obj.removeEventListener = function (type,fn) {
            var list = listeners[type] || [], index = list.indexOf(fn);
            if (index>=0) list.splice(index,1);
        };
        obj._emit = function (type,extra) {
            var event = extra || {}, handlers = (listeners[type] || []).slice();
            event.target = event.currentTarget = obj;
            event.type = type;
            event.preventDefault = function () { event.defaultPrevented = true; };
            if (obj['on'+type]) handlers.unshift(obj['on'+type]);
            handlers.forEach(function (fn) {
                if (typeof fn === 'function') fn.call(obj,event);
                else if (fn && fn.handleEvent) fn.handleEvent(event);
            });
            return event.defaultPrevented;
        };
        return obj;
    }
    function request(tx, source) {
        return events({transaction:tx,source:source,readyState:'pending',error:null,result:undefined});
    }
    function settle(req,value,err) {
        req.readyState = 'done';
        req.result = value;
        req.error = err || null;
        return req._emit(err ? 'error' : 'success');
    }
    /* Explicit tagged encoding avoids silently losing undefined, dates or
     * binary data. Unsupported value types abort the transaction. */
    function encode(v, stack) {
        if (v === null || typeof v === 'string' || typeof v === 'boolean') return v;
        if (v === undefined) return ['u'];
        if (typeof v === 'number') return isFinite(v) ? v : ['n',String(v)];
        if (v instanceof Date) return ['d',v.getTime()];
        if (v instanceof ArrayBuffer) return ['b',Array.prototype.slice.call(new Uint8Array(v))];
        if (!v || typeof v !== 'object') throw error('DataCloneError');
        stack = stack || [];
        if (stack.length >= 64 || stack.indexOf(v)>=0) throw error('DataCloneError');
        stack.push(v);
        var out;
        if (Array.isArray(v)) out = ['a',v.map(function (x) { return encode(x,stack); })];
        else if (Object.getPrototypeOf(v) === Object.prototype || Object.getPrototypeOf(v) === null)
            out = ['o',Object.keys(v).map(function (k) { return [k,encode(v[k],stack)]; })];
        else throw error('DataCloneError');
        stack.pop();
        return out;
    }
    function decode(v) {
        if (!Array.isArray(v)) return v;
        if (v[0]==='u') return undefined;
        if (v[0]==='n') return Number(v[1]);
        if (v[0]==='d') return new Date(v[1]);
        if (v[0]==='b') return new Uint8Array(v[1]).buffer;
        if (v[0]==='a') return v[1].map(decode);
        var obj={};
        v[1].forEach(function (pair) {
            Object.defineProperty(obj,pair[0],{value:decode(pair[1]),enumerable:true,writable:true,configurable:true});
        });
        return obj;
    }
    function path(obj,key) {
        if (Array.isArray(key)) return key.map(function (k) { return path(obj,k); });
        if (key === '') return obj;
        return String(key).split('.').reduce(function (v,k) {
            return v != null && own.call(v,k) ? v[k] : undefined;
        },obj);
    }
    function keyType(v) {
        if (typeof v === 'number' && !isNaN(v)) return 1;
        if (v instanceof Date && !isNaN(v.getTime())) return 2;
        if (typeof v === 'string') return 3;
        if (Array.isArray(v)) { v.forEach(keyType); return 4; }
        throw error('DataError');
    }
    function cmp(a,b) {
        var x = keyType(a), y = keyType(b);
        if (x!==y) return x<y ? -1 : 1;
        if (x===4) {
            for (var i=0;i<Math.min(a.length,b.length);i++) {
                var c=cmp(a[i],b[i]); if (c) return c;
            }
            return cmp(a.length,b.length);
        }
        return a<b ? -1 : a>b ? 1 : 0;
    }
    function Range(a,b,lo,hi) {
        if (a!==undefined) keyType(a);
        if (b!==undefined) keyType(b);
        if (a!==undefined && b!==undefined && (cmp(a,b)>0 || cmp(a,b)===0 && (lo||hi))) throw error('DataError');
        this.lower=a; this.upper=b; this.lowerOpen=!!lo; this.upperOpen=!!hi;
    }
    Range.only=function (k) { keyType(k); return new Range(k,k); };
    Range.lowerBound=function (k,o) { return new Range(k,undefined,o,true); };
    Range.upperBound=function (k,o) { return new Range(undefined,k,true,o); };
    Range.bound=function (a,b,x,y) { return new Range(a,b,x,y); };
    Range.prototype.includes=function (k) {
        return (this.lower===undefined || cmp(k,this.lower)>=(this.lowerOpen?1:0)) &&
            (this.upper===undefined || cmp(k,this.upper)<=(this.upperOpen?-1:0));
    };
    function matches(k,q) { return q==null || (q instanceof Range ? q.includes(k) : cmp(k,q)===0); }

    function records(store,idx,query) {
        var rows=[];
        store.rows.forEach(function (pair) {
            var pk=decode(pair[0]), val=decode(pair[1]), key=idx ? path(val,idx.keyPath) : pk;
            var list=idx && idx.multiEntry && Array.isArray(key) ? key : [key];
            list.forEach(function (k) {
                try { keyType(k); } catch (e) { return; }
                if (matches(k,query)) rows.push({key:k,primaryKey:pk,value:val});
            });
        });
        rows.sort(function (a,b) { return cmp(a.key,b.key) || cmp(a.primaryKey,b.primaryKey); });
        if (idx && idx.unique)
            for (var i=1;i<rows.length;i++) if (!cmp(rows[i-1].key,rows[i].key)) throw error('ConstraintError');
        return rows;
    }

    function transaction(db,scope,mode,record) {
        var tx=events({db:db,mode:mode,error:null}), tasks=[], live=true, running=false;
        var original = '', root = null;
        function check(write) {
            if (!live) throw error('TransactionInactiveError');
            if (write && mode==='readonly') throw error('ReadOnlyError');
        }
        function store(name) {
            var s=record.stores['$'+name];
            if (!s || mode!=='versionchange' && scope.indexOf(name)<0) throw error('NotFoundError');
            return s;
        }
        function enqueue(source,fn,write) {
            check(write);
            var req=request(tx,source);
            tasks.push(function () {
                var result;
                try { result=fn(); }
                catch (e) {
                    if (!settle(req,undefined,e)) throw e;
                    return;
                }
                settle(req,result);
            });
            return req;
        }
        function view(name,index,owner) {
            var meta=store(name), idx=index===null ? null : meta.indices['$'+index];
            if (index!==null && !idx) throw error('NotFoundError');
            var src={name:idx ? index : name,keyPath:(idx||meta).keyPath};
            if (idx) { src.objectStore=owner; src.unique=idx.unique; src.multiEntry=idx.multiEntry; }
            else {
                src.transaction=tx; src.autoIncrement=meta.autoIncrement;
                Object.defineProperty(src,'indexNames',{get:function () { return names(store(name).indices); }});
                src.index=function (k) { check(false); return view(name,String(k),src); };
                src.createIndex=function (k,keyPath,options) {
                    check(true);
                    if (mode!=='versionchange') throw error('InvalidStateError');
                    k=String(k); options=options||{};
                    var s=store(name), def={keyPath:keyPath,unique:!!options.unique,multiEntry:!!options.multiEntry};
                    if (s.indices['$'+k]) throw error('ConstraintError');
                    records(s,def);
                    s.indices['$'+k]=def;
                    return src.index(k);
                };
                src.deleteIndex=function (k) {
                    check(true);
                    if (mode!=='versionchange') throw error('InvalidStateError');
                    if (!store(name).indices['$'+k]) throw error('NotFoundError');
                    delete store(name).indices['$'+k];
                };
                function put(value,external,add) {
                    var val=decode(encode(value));
                    return enqueue(src,function () {
                        var s=store(name), key=external, next=s.next;
                        if (s.keyPath!==null) {
                            if (external!==undefined) throw error('DataError');
                            key=path(val,s.keyPath);
                        }
                        if (key===undefined && s.autoIncrement) {
                            key=next++;
                            if (s.keyPath!==null) {
                                if (!val || typeof val!=='object' || typeof s.keyPath!=='string' ||
                                    !s.keyPath || s.keyPath.indexOf('.')>=0) throw error('DataError');
                                Object.defineProperty(val,s.keyPath,{value:key,enumerable:true,writable:true,configurable:true});
                            }
                        }
                        keyType(key);
                        if (typeof key==='number' && key>=next && isFinite(key)) next=Math.floor(key)+1;
                        var old=s.rows, updated=old.filter(function (p) { return cmp(decode(p[0]),key)!==0; });
                        if (add && old.length!==updated.length) throw error('ConstraintError');
                        updated.push([encode(key),encode(val)]);
                        s.rows=updated;
                        try {
                            Object.keys(s.indices).forEach(function (i) {
                                if (s.indices[i].unique) records(s,s.indices[i]);
                            });
                        } catch (e) { s.rows=old; throw e; }
                        s.next=next;
                        return key;
                    },true);
                }
                src.put=function (v,k) { return put(v,k,false); };
                src.add=function (v,k) { return put(v,k,true); };
                src.clear=function () { return enqueue(src,function () { store(name).rows=[]; },true); };
                src['delete']=function (q) {
                    if (q==null) throw error('DataError');
                    return enqueue(src,function () {
                        var s=store(name);
                        s.rows=s.rows.filter(function (row) { return !matches(decode(row[0]),q); });
                    },true);
                };
            }
            function rows(q) { return records(store(name),idx,q); }
            src.count=function (q) { return enqueue(src,function () { return rows(q).length; }); };
            ['get','getKey','getAll','getAllKeys'].forEach(function (op) {
                src[op]=function (q,n) {
                    var all=op.indexOf('All')>=0, key=op.indexOf('Key')>=0;
                    if (!all && q==null) throw error('DataError');
                    return enqueue(src,function () {
                        var a=rows(q).map(function (r) { return key?r.primaryKey:r.value; });
                        return all ? (n==null?a:a.slice(0,n)) : a[0];
                    });
                };
            });
            function openCursor(q,dir,keyOnly) {
                check(false);
                var req=request(tx,src), list, pos=0;
                dir=dir || 'next';
                function visit() {
                    if (!list) {
                        list=rows(q);
                        if (dir.indexOf('prev')===0) list.reverse();
                        if (dir.indexOf('unique')>=0)
                            list=list.filter(function (r,i) { return !i || cmp(r.key,list[i-1].key); });
                    }
                    if (pos>=list.length) { settle(req,null); return; }
                    var r=list[pos], moved=false;
                    var cursor={source:src,key:r.key,primaryKey:r.primaryKey,direction:dir,request:req};
                    function advance(n) {
                        check(false);
                        if (moved || !(n>=1 && n===Math.floor(n))) throw error('InvalidStateError');
                        moved=true; pos+=n; req.readyState='pending'; tasks.push(visit);
                    }
                    cursor.advance=advance;
                    cursor['continue']=function (key) {
                        var n=1;
                        if (key!==undefined)
                            while (pos+n<list.length && (dir.indexOf('prev')===0 ?
                                cmp(list[pos+n].key,key)>0 : cmp(list[pos+n].key,key)<0)) n++;
                        advance(n);
                    };
                    if (!keyOnly) {
                        cursor.value=r.value;
                        cursor['delete']=function () { return (owner||src)['delete'](r.primaryKey); };
                        cursor.update=function (value) {
                            return (owner||src).put(value,meta.keyPath===null?r.primaryKey:undefined);
                        };
                    }
                    settle(req,cursor);
                }
                tasks.push(visit);
                return req;
            }
            src.openCursor=function (q,d) { return openCursor(q,d,false); };
            src.openKeyCursor=function (q,d) { return openCursor(q,d,true); };
            return src;
        }
        tx.objectStore=function (name) { check(false); return view(String(name),null,null); };
        tx.abort=function () { check(false); live=false; tx.error=error('AbortError'); tx._emit('abort'); };
        tx._run=function (upgrade) {
            if (!live) { if (upgrade) throw tx.error; return; }
            running=true;
            try {
                if (!upgrade) {
                    original=load(true); root=JSON.parse(original||'{}');
                    record=root['$'+db.name];
                    if (!record || record.version!==db.version) throw error('VersionError');
                }
                var budget=50000;
                while (live && tasks.length) {
                    if (!budget--) throw error('QuotaExceededError');
                    tasks.shift()();
                }
                if (!live) { if (upgrade) throw tx.error; return; }
                if (mode!=='readonly' && !upgrade) save(true,JSON.stringify(root),original);
            } catch (e) {
                if (live) {
                    live=false; tx.error=e; tx._emit('error'); tx._emit('abort');
                }
                if (upgrade) throw e;
                return;
            }
            live=false;
            if (!upgrade) tx._emit('complete');
        };
        if (mode!=='versionchange') g.setTimeout(function () { if (!running) tx._run(false); },0);
        return tx;
    }
    function connection(name,record) {
        var db=events({name:name,version:record.version}), closed=false;
        Object.defineProperty(db,'objectStoreNames',{get:function () { return names(record.stores); }});
        db.close=function () { closed=true; };
        db.createObjectStore=function (key,options) {
            if (!db._upgrade) throw error('InvalidStateError');
            options=options||{}; key=String(key);
            if (record.stores['$'+key]) throw error('ConstraintError');
            record.stores['$'+key]={keyPath:options.keyPath==null?null:options.keyPath,
                autoIncrement:!!options.autoIncrement,next:1,indices:dict(),rows:[]};
            return db._upgrade.objectStore(key);
        };
        db.deleteObjectStore=function (key) {
            if (!db._upgrade) throw error('InvalidStateError');
            if (!record.stores['$'+key]) throw error('NotFoundError');
            delete record.stores['$'+key];
        };
        db.transaction=function (scope,mode) {
            if (closed || db._upgrade) throw error('InvalidStateError');
            scope=[].concat(scope).map(String);
            if (!scope.length) throw error('InvalidAccessError');
            scope.forEach(function (key) { if (!record.stores['$'+key]) throw error('NotFoundError'); });
            mode=mode || 'readonly';
            if (mode!=='readonly' && mode!=='readwrite') throw new TypeError('Invalid transaction mode');
            return transaction(db,scope,mode,record);
        };
        return db;
    }
    function open(name,version,removing) {
        name=String(name);
        if (version!==undefined && !(Number(version)>=1 && isFinite(version))) throw new TypeError('Invalid version');
        var req=request(null,null);
        g.setTimeout(function () {
            var db,tx;
            try {
                var before=load(true), root=JSON.parse(before||'{}'), record=root['$'+name];
                if (removing) {
                    if (record) { delete root['$'+name]; save(true,JSON.stringify(root),before); }
                } else {
                    var old=record ? record.version : 0;
                    var next=version===undefined ? old||1 : Math.floor(Number(version));
                    if (next<old) throw error('VersionError');
                    if (!record) record=root['$'+name]={stores:dict()};
                    record.version=next;
                    db=connection(name,record);
                    if (next>old) {
                        req.result=db;
                        req.transaction=db._upgrade=tx=transaction(db,[],'versionchange',record);
                        req._emit('upgradeneeded',{oldVersion:old,newVersion:next});
                        tx._run(true);
                        save(true,JSON.stringify(root),before);
                        req.transaction=db._upgrade=null;
                    }
                }
            } catch (e) {
                if (db) db.close();
                req.transaction=null;
                settle(req,undefined,e); return;
            }
            if (tx) tx._emit('complete');
            settle(req,db);
        },0);
        return req;
    }
    expose('IDBKeyRange',Range);
    expose('indexedDB',{
        open:function (name,version) { return open(name,version,false); },
        deleteDatabase:function (name) { return open(name,undefined,true); },
        cmp:cmp,
        databases:function () {
            return g.Promise.resolve().then(function () {
                var root=JSON.parse(load(true)||'{}');
                return keys(root).map(function (k) { return {name:k,version:root['$'+k].version}; });
            });
        }
    });
})(window);
