"""Android 11 TV limpo na TV Box IK316Q-EMCP_V4.1. Use os atalhos numerados (.bat) ou:

    python tvbox.py preparar | backup | montar | gravar | voltar | recuperar
"""
import hashlib, lzma, os, re, shutil, struct, subprocess, sys, time, urllib.request, zlib

AQUI = os.path.dirname(os.path.abspath(__file__))
DADOS = os.environ.get("TVBOX_DADOS") or os.path.join(AQUI, "dados")
LER, GRAVAR = (os.path.join(AQUI, "bin", x) for x in ("emmc-ler.exe", "emmc-android.exe"))
D = lambda nome: os.path.join(DADOS, nome)

URL = ("https://github.com/soyjoao/redone-ro01-androidtv11/releases/download/v1.0-vanilla/"
       "redone-ro01-los18.1-atv-vanilla-super_sparse.img.xz")
SHA_XZ = "ee7c38b1c85ab7d869a0b71ff814b485caae13bbcd0f8355efad142a954c07cd"
SHA_SPARSE = "70cf195a44184e3786727376dcbf7cbd9951a05452c44b8593100f1707448a98"

# Pacote para quem perdeu os drivers e nao tem backup: ramo "drivers" deste repositorio.
URL_KIT = "https://github.com/FranciscoT963/tvbox-ik316q-android-limpo/raw/drivers/"
KIT = {  # arquivo: (sha256 compactado, sha256 aberto)
    "vendor.img": ("0d5ee97d553af442b1598aea1dd0a406d48251de9b1389cde396e9422e3c4af6",
                   "0582c765bb630fd5a28d34cc8e5e7224285171128b29c55a07ab9968a534cbf8"),
    "mapa-super.img": ("58f089da0369c41b47b44b787ea7e0f065a6a2bdd56372175d19070dff30cdd7",
                       "431b118289639761c0d29d8c38d06852e46a622d7cbf5192cdd199d3b0c1ef3a")}
SHA_BOOT = "57a6791cc1f980433755bc78bb2b7270a9c388f27e23d7b1a7a95f2e40cc1d3d"   # os drivers so servem para este kernel

SETOR, BLOCO, MiB = 512, 131072, 1048576
TOTAL = 14942208                          # setores do eMCP de 8 GB desta placa
SUPER, FIM, UDISK = 237568, 4431872, 6615040   # o gravador so aceita exatamente este mapa


class Erro(Exception):
    pass


def sha(caminho, titulo=None):
    h, n, tam, t = hashlib.sha256(), 0, os.path.getsize(caminho), 0
    with open(caminho, "rb") as f:
        while b := f.read(8 * MiB):
            h.update(b); n += len(b)
            if titulo and (time.time() - t > 1 or n == tam):
                print(f"\r{titulo} {100 * n / tam:5.1f}%", end="", flush=True); t = time.time()
    if titulo: print()
    return h.hexdigest()


def espaco(gb):
    livre = shutil.disk_usage(DADOS).free / 1e9
    if livre < gb: raise Erro(f"Faltou espaco: preciso de {gb} GB livres, ha {livre:.1f} GB.")


def confirma(frase, texto):
    print(texto)
    if input(f"\nPara continuar, digite {frase} e aperte Enter: ").strip() != frase:
        raise Erro("Cancelado. Nada foi gravado.")


def roda(cmd, log=None):
    """Roda um programa de bin/, mostra a saida ao vivo e devolve (codigo, texto)."""
    p = subprocess.Popen(cmd, cwd=DADOS, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    txt = []; f = open(log, "a", encoding="utf-8") if log else None
    for b in p.stdout:
        l = b.decode("ascii", "replace").rstrip(); txt.append(l)
        m = re.search(r"([\d.]+)% ?(.*)", l)
        if m:
            n = int(float(m[1]) // 5)
            print(("\r[" + "#" * n + "-" * (20 - n) + "] " + l)[:110].ljust(110), end="", flush=True)
        else:
            print("\n" + l, end="", flush=True)
        if f: f.write(l + "\n"); f.flush()
    if f: f.close()
    print()
    t = "\n".join(txt)
    if p.wait() and re.search("not found|LIBUSB|libusb", t):
        print("\nA placa nao respondeu em modo FEL. Desconecte, segure o botao no fundo da entrada AV,\n"
              "ligue a USB, conte 3 segundos e solte. Se persistir, confira o driver WinUSB (Zadig).")
    return p.returncode, t


# ---------------------------------------------------------------- leitura das particoes

def gpt(f):
    f.seek(SETOR); h = f.read(92)
    if h[:8] != b"EFI PART": raise Erro("O backup nao tem a tabela de particoes esperada.")
    lba, n, tam, crc = struct.unpack("<QIII", h[72:92]); f.seek(lba * SETOR); t = f.read(n * tam)
    if zlib.crc32(t) != crc: raise Erro("Tabela de particoes corrompida no backup.")
    r = {}
    for i in range(n):
        e = t[i * tam:(i + 1) * tam]
        if any(e[:16]):
            a, b = struct.unpack("<QQ", e[32:48]); r[e[56:128].decode("utf-16le").rstrip("\0")] = (a, b - a + 1)
    return r


def logicas(f, base):
    """{nome: (setor dentro da super, setores)}; so aceita particoes em um unico trecho."""
    f.seek(base * SETOR + 12288); h = f.read(131072)
    if h[:4] != b"0PLA": raise Erro("Particao super nao reconhecida.")
    hs, ts = struct.unpack("<I", h[8:12])[0], struct.unpack("<I", h[44:48])[0]
    if hashlib.sha256(h[hs:hs + ts]).digest() != h[48:80]: raise Erro("Tabela da super corrompida.")
    (po, pn, ps), (eo, _, es) = struct.unpack("<III", h[80:92]), struct.unpack("<III", h[92:104])
    r = {}
    for i in range(pn):
        p = h[hs + po + i * ps:][:ps]; nome = p[:36].rstrip(b"\0").decode(); _, prim, qt, _ = struct.unpack("<IIII", p[36:52])
        if not qt: continue
        if qt != 1: raise Erro(f"Particao {nome} fragmentada: este guia nao serve para a sua placa.")
        n, tipo, ini, _ = struct.unpack("<QIQI", h[hs + eo + prim * es:][:24])
        if tipo: raise Erro(f"Particao {nome} de tipo desconhecido.")
        r[nome] = (ini, n)
    return r


def confere_mapa(f):
    f.seek(0, 2)
    if f.tell() != TOTAL * SETOR: raise Erro("O backup nao tem o tamanho esperado (7.650.410.496 bytes).")
    g = gpt(f)
    if g.get("super") != (SUPER, FIM - SUPER) or g.get("UDISK", (0,))[0] != UDISK:
        raise Erro("O mapa de particoes e diferente do da placa testada. PARE: este guia nao serve para a sua.")
    return g


def confere_placa(f):
    """Recusa qualquer backup cujo mapa ou drivers nao sejam os da placa testada."""
    confere_mapa(f); l = logicas(f, SUPER)
    if set(l) != {"system", "vendor", "product"}: raise Erro(f"Particoes logicas inesperadas: {sorted(l)}")
    ini, n = l["vendor"]; f.seek((SUPER + ini) * SETOR); v = f.read(n * SETOR)
    for x in (b"ro.board.platform=cupid", b"ro.vndk.version=29", b"ro.zygote=zygote32"):
        if x not in v: raise Erro(f"Drivers diferentes dos testados (falta {x.decode()}). PARE.")
    return l


# ---------------------------------------------------------------- passos

def preparar():
    print("Passo 1: conferir o PC e baixar o Android 11 TV\n")
    if os.name != "nt": raise Erro("Os programas de bin/ sao para Windows de 64 bits.")
    soma = dict(reversed(l.replace("*", " ").split()) for l in open(os.path.join(AQUI, "bin", "SHA256SUMS")))
    for p in (LER, GRAVAR):
        if not os.path.exists(p): raise Erro(f"Falta {p}. O antivirus pode ter bloqueado; veja docs/problemas.md.")
        if sha(p) != soma[os.path.basename(p)]: raise Erro(f"{p} esta alterado. Baixe o projeto de novo.")
    xz = D("android11.img.xz")
    if not (os.path.exists(xz) and sha(xz) == SHA_XZ):
        espaco(16); print("Baixando de:\n ", URL)
        t = [0]
        def prog(n, b, tam):
            if time.time() - t[0] > 1: print(f"\r{min(100, 100 * n * b / tam):5.1f}% de {tam / 1e6:.0f} MB", end="", flush=True); t[0] = time.time()
        urllib.request.urlretrieve(URL, xz + ".parte", prog); print()
        if sha(xz + ".parte") != SHA_XZ: raise Erro("O arquivo baixado nao confere com o hash esperado. Nao use.")
        os.replace(xz + ".parte", xz)
    print("Android 11 TV baixado e conferido.\nPronto. Agora: 2-BACKUP.bat")


def backup():
    print("Passo 2: copiar o eMCP inteiro (so leitura; pode levar varias horas)\n")
    img, ok = D("emmc.img"), D("emmc.sha256")
    if os.path.exists(ok): print("O backup ja foi feito e conferido. Agora: 3-MONTAR.bat"); return
    if not os.path.exists(img): espaco(16)
    if roda([LER, "extcsd.bin"])[0]: raise Erro("Nao consegui ler o eMCP.")
    cod, _ = roda([LER, "0", "all", "emmc.img"])
    if cod or os.path.getsize(img) != TOTAL * SETOR: raise Erro("A copia nao terminou. Religue a placa em modo FEL e rode de novo: ela continua de onde parou.")
    print("Relendo amostras da placa para conferir...")
    with open(img, "rb") as f:
        for i in range(8):
            a = (TOTAL // 8 * i) // 256 * 256; t = D("amostra.bin")
            if os.path.exists(t): os.remove(t)
            if roda([LER, str(a), "4096", "amostra.bin"])[0]: raise Erro("Falha ao reler. Rode de novo.")
            f.seek(a * SETOR)
            with open(t, "rb") as x: igual = x.read() == f.read(4096 * SETOR)
            os.remove(t)
            if not igual: raise Erro(f"A amostra {i + 1} difere da copia. Apague emmc.img e refaca o backup.")
    h = sha(img, "Calculando o hash do backup")
    with open(ok, "w") as f: f.write(h + "  emmc.img\n")
    print("BACKUP OK. Guarde uma copia em outro disco e NUNCA o publique: ele tem seus dados.\nAgora: 3-MONTAR.bat")


def descompacta(xz, saida):
    """xz + formato sparse do Android -> imagem crua."""
    H = hashlib.sha256()
    with lzma.open(xz) as f, open(saida, "wb") as o:
        def rd(n):
            b = f.read(n)
            if len(b) != n: raise Erro("Arquivo do Android incompleto.")
            H.update(b); return b
        h = struct.unpack("<IHHHHIIII", rd(28))
        if h[0] != 0xED26FF3A: raise Erro("Formato inesperado.")
        bs, tot, partes = h[5:8]
        for i in range(partes):
            tipo, _, n, tam = struct.unpack("<HHII", rd(12)); L = n * bs
            if tipo == 0xCAC1:
                while L: k = min(L, 8 * MiB); o.write(rd(k)); L -= k
            elif tipo == 0xCAC2:
                v = rd(4)
                if any(v):
                    while L: k = min(L, 8 * MiB); o.write(v * (k // 4)); L -= k
                else: o.seek(L, 1)
            elif tipo == 0xCAC3: o.seek(L, 1)
            else: rd(tam - 12)
        o.truncate(tot * bs)
    if H.hexdigest() != SHA_SPARSE: raise Erro("O Android descompactado nao confere.")


def baixa_kit():
    for nome, (h_xz, h) in KIT.items():
        if os.path.exists(D(nome)) and sha(D(nome)) == h: continue
        xz = D(nome + ".xz")
        if not (os.path.exists(xz) and sha(xz) == h_xz):
            print("Baixando", URL_KIT + nome + ".xz")
            try: urllib.request.urlretrieve(URL_KIT + nome + ".xz", xz)
            except OSError as e: raise Erro(f"Nao consegui baixar ({e}). Baixe {nome}.xz do ramo 'drivers' e ponha em {DADOS}.")
            if sha(xz) != h_xz: raise Erro(f"{nome}.xz nao confere com o hash esperado. Nao use.")
        with lzma.open(xz) as a, open(D(nome), "wb") as b: shutil.copyfileobj(a, b, 8 * MiB)
        if sha(D(nome)) != h: raise Erro(f"{nome} nao confere com o hash esperado. Nao use.")


def recuperar():
    print("Recuperar os drivers com o pacote de outra placa (NAO TESTADO em uma placa)\n")
    montar(kit=True)


def montar(kit=False):
    if not kit: print("Passo 3: juntar o Android novo com os drivers do SEU backup (so no PC)\n")
    if not os.path.exists(D("emmc.sha256")): raise Erro("Faca o backup primeiro (2-BACKUP.bat).")
    if not os.path.exists(D("android11.img.xz")): raise Erro("Rode primeiro 1-PREPARAR.bat.")
    if sha(D("emmc.img"), "Conferindo o backup") != open(D("emmc.sha256")).read().split()[0]: raise Erro("O backup mudou desde que foi feito.")
    for n in ("alvo.sha256", "volta.sha256"):
        if os.path.exists(D(n)): os.remove(D(n))
    espaco(7)
    with open(D("emmc.img"), "rb") as src:
        if kit:
            g = confere_mapa(src); a, n = g.get("boot", (0, 0)); src.seek(a * SETOR)
            if hashlib.sha256(src.read(n * SETOR)).hexdigest() != SHA_BOOT:
                raise Erro("O boot da sua placa nao e o de fabrica testado, e os drivers so servem para ele. PARE.")
            baixa_kit()
            with open(D("mapa-super.img"), "rb") as m: antigo = logicas(m, 0)
            print("Particoes e boot iguais aos da placa testada.")
        else:
            antigo = confere_placa(src); print("Mapa e drivers iguais aos da placa testada.")
        print("Descompactando o Android..."); descompacta(D("android11.img.xz"), D("super.img"))
        with open(D("super.img"), "rb") as nv, open(D("alvo.img"), "w+b") as alvo, open(D("volta.img"), "wb") as volta:
            novo = logicas(nv, 0); src.seek(0)
            r = FIM * SETOR
            while r: b = src.read(min(r, 8 * MiB)); alvo.write(b); volta.write(b); r -= len(b)
            if kit:
                for nome, para in (("mapa-super.img", 0), ("vendor.img", antigo["vendor"][0])):
                    alvo.seek((SUPER + para) * SETOR)
                    with open(D(nome), "rb") as x: shutil.copyfileobj(x, alvo, 8 * MiB)
            for k in ("system", "product"):
                (de, n), (para, cabe) = novo[k], antigo[k]
                if n > cabe: raise Erro(f"{k} nao cabe na sua placa.")
                nv.seek(de * SETOR); alvo.seek((SUPER + para) * SETOR); r = n * SETOR
                while r: b = nv.read(min(r, 8 * MiB)); alvo.write(b); r -= len(b)
            alvo.flush(); alvo.seek(0); src.seek(0)
            L = [i for i in range(FIM * SETOR // BLOCO) if alvo.read(BLOCO) != src.read(BLOCO)]
            if L[0] * 256 < SUPER // 256 * 256: raise Erro("Erro interno: a lista atinge o carregador.")
            a, n = antigo["vendor"]
            alvo.seek((SUPER + a) * SETOR); src.seek((SUPER + a) * SETOR)
            v = hashlib.sha256(alvo.read(n * SETOR)).hexdigest()
            if v != (KIT["vendor.img"][1] if kit else hashlib.sha256(src.read(n * SETOR)).hexdigest()): raise Erro("Erro interno: os drivers mudaram.")
    os.remove(D("super.img"))
    L += [UDISK // 256 + i for i in range(32)]      # zera o inicio dos dados; o Android formata ao iniciar
    with open(D("blocos.txt"), "w") as f: f.write("\n".join(map(str, L)))
    for n in ("alvo", "volta"):
        if roda([GRAVAR, "simular", n + ".img", "blocos.txt"])[0]: raise Erro("A simulacao falhou.")
        h = sha(D(n + ".img"))
        with open(D(n + ".sha256"), "w") as f: f.write(h)
    print(f"Montado e testado no PC ({len(L)} blocos a gravar). Agora: 4-GRAVAR.bat")


def grava(nome, frase, texto):
    if not os.path.exists(D(nome + ".sha256")): raise Erro("Rode antes 3-MONTAR.bat.")
    if sha(D(nome + ".img"), "Conferindo a imagem") != open(D(nome + ".sha256")).read(): raise Erro("A imagem mudou. Rode 3-MONTAR.bat de novo.")
    confirma(frase, texto)
    log = D(f"gravar-{nome}.log"); de = 0
    if os.path.exists(log):
        t = open(log, encoding="utf-8").read(); m = re.findall(r"gravando (\d+)/", t)
        if m and "TERMINOU OK" not in t:
            de = int(m[-1]); print(f"Continuando do bloco {de}.")
        else: os.remove(log)
    total = len(open(D("blocos.txt")).read().split())
    if de < total:
        cod, _ = roda([GRAVAR, "gravar", nome + ".img", "blocos.txt", str(de)], log)
        if cod: raise Erro("A gravacao parou. Nao tente iniciar a TV Box: religue em modo FEL e rode este passo de novo.")
    print("Gravado. Relendo tudo para conferir...")
    cod, t = roda([GRAVAR, "conferir", nome + ".img", "blocos.txt"])
    if os.path.exists(log): os.remove(log)
    if cod or "TERMINOU OK" not in t: raise Erro("A conferencia falhou. Nao inicie a TV Box: religue em modo FEL e rode este passo de novo.")
    print("\nPRONTO: 100% gravado e conferido.\nDesconecte a USB, ligue o HDMI e inicie SEM apertar o botao. O primeiro inicio leva varios minutos.")


def gravar():
    print("Passo 4: gravar o Android 11 TV no eMCP\n")
    grava("alvo", "GRAVAR", "\nISTO APAGA o Android atual e todos os dados da TV Box.\n"
          "Pode dar errado e inutilizar a placa. Deixe so a placa na USB (sem HDMI, pendrive ou rede),\n"
          "em modo FEL, e nao mexa no cabo ate aparecer PRONTO.")


def voltar():
    print("Voltar ao sistema de fabrica (NAO TESTADO na placa)\n")
    grava("volta", "VOLTAR COM VIRUS", "\nISTO REGRAVA o sistema do seu backup, COM o virus de fabrica, e apaga os dados.\n"
          "Este passo so foi testado no PC, nunca em uma placa.")


if __name__ == "__main__":
    passos = {f.__name__: f for f in (preparar, backup, montar, gravar, voltar, recuperar)}
    if len(sys.argv) != 2 or sys.argv[1] not in passos: raise SystemExit(__doc__)
    os.makedirs(DADOS, exist_ok=True)
    try: passos[sys.argv[1]]()
    except Erro as e: raise SystemExit(f"\nPAROU: {e}")
    except KeyboardInterrupt: raise SystemExit("\nInterrompido por voce.")
