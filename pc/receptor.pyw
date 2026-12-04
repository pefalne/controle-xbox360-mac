# Receptor do controle do Mac (roda no PC Windows, escondido, ao ligar o Windows).
# Recebe os botões pela rede (Tailscale) e aperta num controle de Xbox 360 virtual (ViGEmBus).
# O controle virtual SÓ existe enquanto o Mac está mandando sinal:
# - aparece no primeiro sinal do Mac;
# - solta todos os botões após 1 s sem sinal;
# - some depois de 10 s sem sinal (assim não atrapalha o controle de verdade do PC).
import os, socket, struct, time, traceback

PORTA = 45360
SOLTAR_APOS = 1.0
REMOVER_APOS = 10.0
LOG = os.path.join(os.environ.get("ProgramData", "C:\\ProgramData"), "ControleMac", "receptor.log")

def log(msg):
    try:
        with open(LOG, "a", encoding="utf-8") as f:
            f.write(time.strftime("%d/%m %H:%M:%S ") + msg + "\n")
    except OSError:
        pass

def main():
    import vgamepad as vg
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.bind(("0.0.0.0", PORTA))
    except OSError:
        log("Outro receptor já está rodando; este foi fechado.")
        raise SystemExit
    s.settimeout(0.5)
    log("Receptor ligado na porta %d (controle virtual desligado)" % PORTA)
    g = None
    ult_seq, ult_t, solto = 0, 0.0, True
    while True:
        try:
            d, addr = s.recvfrom(64)
        except socket.timeout:
            if g is not None:
                parado = time.time() - ult_t
                if parado > REMOVER_APOS:
                    g.reset(); g.update()
                    g = None  # remove o controle virtual do Windows
                    ult_seq = 0
                    log("Mac parou: controle virtual removido")
                elif parado > SOLTAR_APOS and not solto:
                    g.reset(); g.update(); solto = True
            continue
        if len(d) != 20 or d[:4] != b"X360":
            continue
        seq = struct.unpack("<I", d[4:8])[0]
        if seq <= ult_seq and ult_seq - seq < 100000:  # pacote atrasado
            continue
        ult_seq, ult_t, solto = seq, time.time(), False
        if g is None:
            g = vg.VX360Gamepad()
            log("Mac conectou (%s): controle virtual criado" % addr[0])
        btn, lt, rt, lx, ly, rx, ry = struct.unpack("<HBBhhhh", d[8:20])
        r = g.report
        r.wButtons, r.bLeftTrigger, r.bRightTrigger = btn, lt, rt
        r.sThumbLX, r.sThumbLY, r.sThumbRX, r.sThumbRY = lx, ly, rx, ry
        g.update()

try:  # log não cresce para sempre
    if os.path.getsize(LOG) > 500000:
        os.remove(LOG)
except OSError:
    pass

while True:
    try:
        main()
    except Exception:
        log("Erro:\n" + traceback.format_exc())
        time.sleep(5)
