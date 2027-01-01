"""Flatten the connected 160VU SPICE deck into native MNA devices."""
import ast
from collections import Counter, defaultdict
import math
from pathlib import Path
import re
import sys

source, bias_file, dest = map(Path, sys.argv[1:])
top, subs, models, devices = [], {}, {}, []
scales = dict(meg=1e6, t=1e12, g=1e9, k=1e3, m=1e-3, u=1e-6,
              n=1e-9, p=1e-12, f=1e-15, a=1e-18)
literal = re.compile(r"(?<![\w.])((?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?)((?!e[+-]?\d)[a-z]+)(?![\w.])")

def evaluate(value, scope):
    if "?" in value:
        cond, branches = value.strip("{}").split("?",1)
        yes,no=branches.split(":",1)
        return evaluate(yes if evaluate(cond,scope) else no, scope)
    value = literal.sub(lambda m: repr(float(m[1]) * next(
        (v for k, v in scales.items() if m[2].startswith(k)), 1)), value.strip().strip("{}").strip())
    tree = ast.parse(value, mode="eval")
    allowed = (ast.Expression, ast.Load, ast.Constant, ast.Name, ast.BinOp,
               ast.UnaryOp, ast.Add, ast.Sub, ast.Mult, ast.Div, ast.USub, ast.UAdd, ast.Call, ast.Compare, ast.Eq, ast.NotEq)
    if any(not isinstance(node, allowed) for node in ast.walk(tree)):
        raise ValueError(f"unsupported parameter expression {value!r}")
    return float(eval(compile(tree, "<circuit-parameter>", "eval"), {"__builtins__": {}},
                      dict(log10=math.log10, max=max, min=min, **scope)))

def read(path, title=False):
    lines = []
    for line in path.read_text(encoding="latin-1").splitlines()[int(title):]:
        line = line.lower().strip().strip("\x1a")
        if not line or line.startswith("*"):
            continue
        if line.startswith("+"):
            lines[-1] += " " + line[1:].strip()
        else:
            lines.append(line)
    current = top
    for line in lines:
        args = line.split()
        directive = args[0]
        if directive == ".include":
            read(next(p for p in path.parent.rglob("*") if p.relative_to(path.parent).as_posix().lower() == args[1]))
        elif directive == ".subckt":
            split = args.index("params:") if "params:" in args else len(args)
            current = []
            subs[args[1]] = (args[2:split], args[split+1:], current)
        elif directive == ".ends":
            current = top
        elif directive not in {".end",".options",".temp",".nodeset",".ic"}:
            current.append(line)

def expand(lines, prefix="", mapping=None, parent=None):
    mapping = mapping or {}
    env = dict(parent or {})
    for line in lines:
        if line.startswith(".param "):
            for field in line.split()[1:]:
                k, v = field.split("=", 1)
                env[k] = evaluate(v, env)
        if line.startswith(".model "):
            m = re.fullmatch(r"\.model\s+(\S+)\s+(\w+)\s*\(\s*(.*?)\s*\)", line)
            if not m:
                raise ValueError(line)
            models[prefix+m[1]] = (m[2], {k:evaluate(v,env) for k,v in
                                       re.findall(r"(\w+)\s*=\s*([^ ,]+)", m[3])})
    def node(n):
        return "0" if n == "0" else mapping.get(n, prefix+n)
    for line in lines:
        orig, *args = line.split()
        kind, name = orig[0], prefix+orig
        if orig in {".model", ".param"}:
            continue
        if kind == "x":
            split = next((i for i,v in enumerate(args) if "=" in v), len(args))
            pins, defaults, body = subs[args[split-1]]
            controls = dict(env)
            for argument in [*defaults,*args[split:]]:
                k,v = argument.split("=", 1)
                controls[k] = evaluate(v, controls)
            expand(body,name+".",dict(zip(pins,map(node,args[:split-1]),strict=True)),controls)
            continue
        pins = list(map(node,args[:3 if kind in "qj" else 2]))
        if kind in "dqj":
            modelpos=3 if kind in "qj" else 2
            raw_model=args[modelpos]
            value=prefix+raw_model if prefix+raw_model in models else raw_model
            if kind=="q" and len(args)>4:
                attr=args[4]
                area=evaluate(attr.split("=",1)[-1],env)
                typ,md=models[value]
                scaled=dict(md)
                for k in ("is","ise","isc","ikf","ikr","cje","cjc"):
                    if k in scaled:scaled[k]*=area
                for k in ("rb","rc","re"):
                    if k in scaled:scaled[k]/=area
                value=name+"#area"
                models[value]=(typ,scaled)
        elif kind=="c" and args[2].startswith("q="):
            # Explicit charge polynomial from CAP_FILM/CAP_ELEC, with the
            # same orientation and state equation in SPICE and native BDF2.
            expr=args[2][2:].strip("'")
            if expr=="cm*(v(x,b)+v(x,b)^2*(a2+a3*v(x,b))/(1+v(x,b)^2/vb2))":
                # Bounded SSL V19 tantalum / ceramic charge, represented directly in MNA.
                value=(env["cm"],env["a2"],env["a3"],env["vb2"])
            else:
                assert expr.endswith("*(v(x,b)+a2*v(x,b)^2+a3*v(x,b)^3)"),expr
                value=(evaluate(expr.split("*(v(x,b)")[0],env),env["a2"],env["a3"],0.)
        elif kind in "rcvi":
            expr = " ".join(a for a in args[2:] if not a.startswith(("tc1=","tc2="))) if kind=="r" else (args[3] if args[2] == "dc" else args[2])
            value = 0 if name in {"vinp","vinm"} else evaluate(expr, env)
        elif kind=="b":
            typ,expr=" ".join(args[2:]).split("=",1)
            expr=literal.sub(lambda m: repr(float(m[1])*next(v for k,v in scales.items() if m[2].startswith(k))),expr.strip("{}"))
            deps=[]
            def repl(m):
                def var(term):
                    if term not in deps:deps.append(term)
                    return "u"+str(deps.index(term))
                if m[1]=="v":
                    ports=m[2].split(",")
                    if len(ports)==2:return "("+var(node(ports[0]))+"-"+var(node(ports[1]))+")"
                    assert len(ports)==1
                    return var(node(ports[0]))
                return var(prefix+m[2])
            expr=re.sub(r"\b([vi])\(([^)]+)\)",repl,expr)
            tree=ast.parse(expr,mode="eval")
            def emit(n):
                if isinstance(n,ast.Expression):return emit(n.body)
                if isinstance(n,ast.Constant):return f"Dual({n.value:.17g})"
                if isinstance(n,ast.Name):
                    if n.id.startswith("u") and n.id[1:].isdigit():return n.id
                    return f"Dual({env[n.id]:.17g})"
                if isinstance(n,ast.UnaryOp):return "(-"+emit(n.operand)+")" if isinstance(n.op,ast.USub) else emit(n.operand)
                if isinstance(n,ast.BinOp):return "("+emit(n.left)+{ast.Add:"+",ast.Sub:"-",ast.Mult:"*",ast.Div:"/"}[type(n.op)]+emit(n.right)+")"
                if isinstance(n,ast.Call) and n.func.id in ("min","max"):return "d"+n.func.id+"("+",".join(emit(x) for x in n.args)+")"
                raise ValueError("unsupported behavioral expression "+ast.dump(n))
            value=(typ, deps, emit(tree))
        elif kind in "egfh":
            parts = args[2:]
            if parts[0].startswith("poly("):
                count = int(parts.pop(0)[5:-1])
                ctrl = ([tuple(map(node,v.strip("()").split(","))) for v in parts[:count]]
                        if kind == "e" else [prefix+v for v in parts[:count]])
                coeff = [evaluate(arg,env) for arg in parts[count:]]
                if len(coeff) != count+1:
                    raise ValueError(line)
                value = ctrl, coeff[0], coeff[1:]
            elif kind in "eg":
                value = [(node(parts[0]),node(parts[1]))], 0, [evaluate(parts[2],env)]
            else:
                value = [prefix+parts[0]], 0, [evaluate(parts[1],env)]
        else:
            raise ValueError(line)
        devices.append((kind,name,pins,value))

read(source, True)
expand(top)
used = {ctrl for k,_,_,d in devices if k in "fh" for ctrl in d[0]}
used |= {term for k,_,_,d in devices if k=="b" for term in d[1] if term.split(".")[-1].startswith("v") and any(r[1]==term and r[0]=="v" for r in devices)}
rail_sources = {"vregp":1,"vregn":2,"vraw_p":3,"vraw_n":4}
known = {"0": (0,0)}
known_codes = dict(vinp=2,vinm=1,vsec1=5,vsec2=6)
nodes, branches = [], []
for kind,name,pins,data in devices:
    if kind == "v" and pins[1] == "0" and name not in used and name not in rail_sources:
        known[pins[0]] = (known_codes.get(name,0),data)
    elif kind in "veh" or (kind=="b" and data[0]=="v"):
        branches.append(name)
extra = {}
for kind,name,pins,data in devices:
    ctrls = [n for pair in data[0] for n in pair] if kind in "eg" else ([n for n in data[1] if n not in branches] if kind=="b" else [])
    for node in [*pins,*ctrls]:
        if node not in known and node not in nodes:
            nodes.append(node)
    if kind in "dqj":
        keys = ("rc","rb","re") if kind == "q" else (("rd","rs") if kind=="j" else ("rs",))
        labels = ("collector","base","emitter") if kind == "q" else (("drain","source") if kind=="j" else ("pos",))
        selectedpins=[pins[0],pins[2]] if kind=="j" else pins
        for key,node,label in zip(keys,selectedpins,labels):
            if models[data][1].get(key):
                extra[name+"#"+label] = node
                nodes.append(name+"#"+label)

variables = nodes+branches
index = {n:i for i,n in enumerate(variables)}
known_index = {n:-i-1 for i,n in enumerate(known)}
def ix(node):
    return index[node] if node in index else known_index[node]
def spice_name(name):
    if "." not in name:
        return name
    path,local = name.rsplit(".",1)
    return f"{local[0]}.{path}.{local}"

header, values = bias_file.read_text(encoding="latin-1").split("Values:",1)
vectors = re.findall(r"(?m)^\s*\d+\s+([vi]\([^\n]+?\))\s+\w+\s*$",header)
values = [float(s) for s in values.split()[1:]]
count = int(re.search(r"No. Variables: (\d+)",header)[1])
assert len(values) >= count and len(vectors) in {count,count-1}
op = dict(zip(vectors,values[-len(vectors):]))
def bias(name):
    if name in extra:
        instance,pin = name.split("#")
        ext = extra[name]
        return op.get(f"v({spice_name(instance)}#{pin})",
                      op.get(f"v({ext})",known.get(ext,(0,0))[1]))
    if name in nodes:
        key=f"v({name})"
        if key in op:return op[key]
        # The new series loss and absorption nodes are initialized from the
        # previous cap's dielectric potential (zero loss/DA current). Never
        # silently initialize unrelated missing nodes.
        m=re.fullmatch(r"(xc(?:9|10|11|12|14|15|19|20|21|22|23|24|25|26|27|28|32|33|35))\.(x|s|d[123])",name)
        if m:
            dielectric = f"v({m[1]}.x)"
            if dielectric in op:return op[dielectric]
            terminals = dict(xc9="p35",xc10="f35",xc19="p34",xc20="f34",
                             xc14="vcout",xc22="oa6c22",xc23="oa6p",xc24="oa6vn",
                             xc25="oa6n",xc26="oa6c1",xc32="outminus",xc33="compamp")
            return op[f"v({terminals[m[1]]})"]
        raise KeyError(key)
    branch = spice_name(name)
    return op.get(f"i({branch})",op.get("i(a$poly$"+branch+")",0.))

def fmt(x):
    return format(x,".17g")

cpp = ["// Generated from the 160VU connected engineering SPICE deck.",
       "inline void loadDeck(Circuit& c) {", f"    c.nodes = {len(nodes)};",
       f"    c.size = {len(variables)};", f"    c.out = {ix('outplus')};",
       f"    c.control = {ix('ctrl')};", f"    c.drive = {ix('drive')};", f"    c.rectout = {ix('rectout')};", f"    c.outMinus = {ix('outminus')};", f"    c.level = {ix('level')};",
       "    c.bias = {" + ", ".join(fmt(bias(k)) for k in variables) + "};"]
for kind,value in known.values():
    cpp.append(f"    c.constants.push_back({{{kind}, {fmt(value)}}});")
sets = {"d":("is n rs cjo vj m tt fc bv ibv",[1e-14,1,0,0,1,.5,0,.5,0,1e-3]),
        "q":("is bf nf vaf ikf ise ne br nr var ikr isc nc rb rc re cje vje mje cjc vjc mjc tf tr fc",
             [1e-16,100,1,0,0,0,1.5,1,1,0,0,0,2,0,0,0,0,.75,.33,0,.75,.33,0,0,.5]),
        "j":("vto beta is lambda",[-2,1e-4,1e-14,0])}
types = {"d":{"d"},"q":{"npn","pnp"},"j":{"njf","pjf"}}
groups = defaultdict(list)
behaviors=[]
unsupported=defaultdict(set)
# IEC 60195 noise index in dB relative to 1 uV/V per decade.
# Tolerance labels in the original 160 factory assembly BOM are material proxies,
# NOT measured noise indices. Values are documented sensitivity assumptions.
precision = {"r14","r15","r18","r19","r21","r22","r23","r24","r30","r31","r35","r38","r48","r49","r50","r58","r69","r71","r72","r79","r83","r84","r92"}
pots = {"r27a","r27b","r34a","r34b","r40a","r40b","r43","r51a","r51b","r56a","r56b","r59a","r59b","r62a","r62b","r63a","r63b","r70a","r70b","r80a","r80b"}
def noise_profile(name, resistance):
    # Outside the modeled hardware, and unpopulated selection placeholders.
    if name in {"rsp","rsm","rload"} or resistance>=1e12:
        return 0.,False
    if name in pots: return 1e-6*10**(-15/20),True
    if name in precision: return 1e-6*10**(-35/20),True
    if name.startswith(("x200.r","x208.r")) and "." not in name.split(".",1)[1]:
        return 1e-6*10**(-25/20),True
    if re.fullmatch(r"r\d+[a-z]*",name): return 1e-6*10**(-20/20),True
    # Die equivalent resistances and capacitor loss/DA/leakage have Johnson
    # noise, but do not pretend they are discrete carbon-film resistors.
    return 0.,True

for kind,name,pins,data in devices:
    a,b = map(ix,pins[:2])
    def add(list_name,values):
        cpp.append("    c."+list_name+".push_back({"+values+"}); // "+name)
    if kind=="v" and name not in used and pins[1]=="0" and name not in rail_sources:
        continue
    if kind=="r":
        ni,thermal=noise_profile(name,data)
        add("resistors",f"{a}, {b}, {fmt(1/data)}, {dict(r70a=1,r70b=2,r40a=3,r40b=4,r80a=5,r80b=6).get(name,0)}, {fmt(ni)}, {str(thermal).lower()}")
    elif kind in "ci":
        if kind=="c":
            c,alpha,beta,vb2=data if isinstance(data,tuple) else (data,0.,0.,0.)
            add("capacitors",f"{a}, {b}, {fmt(c)}, {fmt(alpha)}, {fmt(beta)}, {fmt(vb2)}")
        else:
            add("currents",f"{a}, {b}, {fmt(data)}")
    elif kind=="v":
        add("sources",f"{a}, {b}, {ix(name)}, {fmt(data)}, {rail_sources.get(name,0)}")
    elif kind=="b":
        typ,deps,expr=data
        ci=len(behaviors)
        if typ=="v":
            k=ix(name)
            add("sources",f"{a}, {b}, {k}, 0")
            a,b=k,ix("0")
            expr="(-"+expr+")"
        add("behaviors",f"{a}, {b}, {ci}, {{"+", ".join(str(ix(n)) for n in deps)+"}")
        behaviors.append((deps,expr))
    elif kind in "egfh":
        ctrls,offset,gains=data
        multiplier=1
        if kind in "eh":
            k=ix(name)
            add("sources",f"{a}, {b}, {k}, {fmt(offset)}")
            a,b,multiplier=k,ix("0"),-1
        elif offset:
            add("currents",f"{a}, {b}, {fmt(offset)}")
        for ctrl,gain in zip(ctrls,gains,strict=True):
            if gain:
                p,m=(ix(ctrl),ix("0")) if kind in "fh" else map(ix,ctrl)
                add("controlled",f"{a}, {b}, {p}, {m}, {fmt(gain*multiplier)}")
    else:
        model,md=models[data]
        keys,defaults=sets[kind]
        keys=keys.split()
        assert model in types[kind],(name,model)
        unsupported[kind].update(set(md)-set(keys)-({"rd","rs","cgs","cgd","pb"} if kind=="j" else set()))
        indices=list(map(ix,pins))
        series=((0,"rc","collector"),(1,"rb","base"),(2,"re","emitter")) if kind=="q" else (((0,"rd","drain"),(2,"rs","source")) if kind=="j" else ((0,"rs","pos"),))
        for i,key,label in series:
            if md.get(key):
                inner=ix(name+"#"+label)
                add("resistors",f"{indices[i]}, {inner}, {fmt(1/md[key])}, 0")
                indices[i]=inner
        sign = -1 if model in {"pnp","pjf"} else 1
        model_values=", ".join(fmt(md.get(k,d)) for k,d in zip(keys,defaults,strict=True)
                               if k not in {"rs","rc","rb","re"})
        groups[(kind,model_values,sign)].append((indices,name))
        if kind=="j":
            # Junction charge (zero-current diode stamp) at gate-source and gate-drain.
            for j,key in [(2,"cgs"),(0,"cgd")]:
                if md.get(key,0)>0:
                    v=[indices[1],indices[j]] if sign==1 else [indices[j],indices[1]]
                    m=", ".join(map(fmt,[0,1,md[key],md.get("pb",1),.5,0,.5,0,.001]))
                    groups[("d",m,1)].append((v,name+"#"+key))
offsets=defaultdict(int)
calls=defaultdict(list)
variants={"d":("diodes","DModel"),"q":("bjts","QModel"),"j":("jfets","JModel")}
for (kind,model,sign),members in groups.items():
    container,model_type=variants[kind]
    for terminals,name in members:
        cpp.append(f"    c.{container}.push_back({{{', '.join(map(str,terminals))}}}); // {name}")
    params=f"{model_type}{{{model}}}" if kind=="d" else f"{model_type}{{{model}}}, {sign}"
    calls[kind].append(f"    stamp.template operator()<{params}>({offsets[kind]}, {len(members)});")
    offsets[kind]+=len(members)
cpp.append("}")
cpp+=["template<class Get> inline Dual evaluate_behavior(int id,Get get) {","switch(id) {"]
for i,(deps,expr) in enumerate(behaviors):
    cpp.append(f"case {i}: {{")
    for j,n in enumerate(deps):cpp.append(f"auto u{j}=get({j});")
    cpp.append("return "+expr+";}")
cpp+=["default: return Dual(0);","}}"]
for kind,(container,_) in variants.items():
    cpp+=["template<class Stamp>", f"inline void stamp_{container}(Stamp&& stamp) {{", *calls[kind], "}"]
dest.parent.mkdir(parents=True,exist_ok=True)
dest.write_text("\n".join(cpp)+"\n")
dest.with_name("node_map.txt").write_text("\n".join(f"{i} {n}" for i,n in enumerate(variables))+"\n")
print("Unsupported device parameters (must validate before release):",dict(unsupported))
print("Components:",dict(Counter(row[0] for row in devices)),
      "unknowns:",len(variables),"fixed voltages:",len(known))

