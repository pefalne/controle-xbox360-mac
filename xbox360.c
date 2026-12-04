// Driver em modo usuário para controle Xbox 360 com fio (045e:028e) no macOS 12+.
// Lê o controle pelo USB (sem kext) e manda para o PC pela rede (o PC cria um controle Xbox virtual).
// Uso: xbox360 <IP do PC> [porta]  |  xbox360 --teste (mostra os botões no terminal)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <mach/mach_time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/usb/IOUSBLib.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define VID 0x045e
#define PID 0x028e

typedef IOUSBDeviceInterface320 **DevIf;
typedef IOUSBInterfaceInterface300 **IntfIf;

static volatile int rodando = 1;
static void parar(int s) { (void)s; rodando = 0; }

static DevIf abrir_dispositivo(void) {
    CFMutableDictionaryRef m = IOServiceMatching(kIOUSBDeviceClassName);
    int v = VID, p = PID;
    CFDictionarySetValue(m, CFSTR(kUSBVendorID), CFNumberCreate(NULL, kCFNumberIntType, &v));
    CFDictionarySetValue(m, CFSTR(kUSBProductID), CFNumberCreate(NULL, kCFNumberIntType, &p));
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, m);
    if (!svc) return NULL;
    IOCFPlugInInterface **plug = NULL; SInt32 score;
    kern_return_t kr = IOCreatePlugInInterfaceForService(svc, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score);
    IOObjectRelease(svc);
    if (kr || !plug) { fprintf(stderr, "plugin do dispositivo falhou: 0x%x\n", kr); return NULL; }
    DevIf dev = NULL;
    (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBDeviceInterfaceID320), (LPVOID *)&dev);
    (*plug)->Release(plug);
    return dev;
}

static IntfIf abrir_interface(DevIf dev) {
    IOUSBFindInterfaceRequest req = { kIOUSBFindInterfaceDontCare, kIOUSBFindInterfaceDontCare,
                                      kIOUSBFindInterfaceDontCare, kIOUSBFindInterfaceDontCare };
    io_iterator_t it; io_service_t s;
    if ((*dev)->CreateInterfaceIterator(dev, &req, &it)) return NULL;
    IntfIf intf = NULL;
    while ((s = IOIteratorNext(it))) {
        IOCFPlugInInterface **plug = NULL; SInt32 score;
        if (!IOCreatePlugInInterfaceForService(s, kIOUSBInterfaceUserClientTypeID, kIOCFPlugInInterfaceID, &plug, &score) && plug) {
            IntfIf i = NULL;
            (*plug)->QueryInterface(plug, CFUUIDGetUUIDBytes(kIOUSBInterfaceInterfaceID300), (LPVOID *)&i);
            (*plug)->Release(plug);
            UInt8 num = 255; if (i) (*i)->GetInterfaceNumber(i, &num);
            if (i && num == 0 && !intf) intf = i; else if (i) (*i)->Release(i);
        }
        IOObjectRelease(s);
    }
    IOObjectRelease(it);
    return intf;
}

// ---- Ponte Mac -> PC (UDP) ----
// Pacote: "X360" + seq(4) + 12 bytes do relatório original (botões, gatilhos, analógicos), igual ao XInput.
static int sock = -1; static struct sockaddr_in destino;
static uint8_t estado[12]; static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER; static uint32_t seq = 0;
static void enviar(void) {
    uint8_t pk[20]; memcpy(pk, "X360", 4);
    pthread_mutex_lock(&trava); uint32_t s = ++seq; memcpy(pk + 4, &s, 4); memcpy(pk + 8, estado, 12); pthread_mutex_unlock(&trava);
    sendto(sock, pk, sizeof pk, 0, (struct sockaddr *)&destino, sizeof destino);
}
static void *reenviar(void *x) { (void)x; while (rodando) { enviar(); usleep(40000); } return NULL; } // reenvia (a internet perde pacotes)

static int sessao(int teste) {
    DevIf dev = NULL; int avisou = 0;
    while (rodando && !(dev = abrir_dispositivo())) { if (!avisou++) fprintf(stderr, "Esperando o controle no USB...\n"); sleep(1); }
    if (!dev) return 0;
    IOReturn r = (*dev)->USBDeviceOpen(dev);
    if (r) { fprintf(stderr, "Não abriu o controle (0x%x). Feche o Chrome/site que esteja usando o controle.\n", r); (*dev)->Release(dev); sleep(3); return 1; }
    IOUSBConfigurationDescriptorPtr cfg;
    if (!(*dev)->GetConfigurationDescriptorPtr(dev, 0, &cfg)) (*dev)->SetConfiguration(dev, cfg->bConfigurationValue);
    usleep(300000);
    IntfIf intf = abrir_interface(dev);
    if (!intf || (*intf)->USBInterfaceOpen(intf)) { fprintf(stderr, "Não abriu a interface do controle.\n"); (*dev)->USBDeviceClose(dev); (*dev)->Release(dev); sleep(2); return 1; }
    UInt8 n = 0, pin = 0, pout = 0; (*intf)->GetNumEndpoints(intf, &n);
    for (UInt8 i = 1; i <= n; i++) {
        UInt8 dir, num, tipo, intv; UInt16 maxp;
        (*intf)->GetPipeProperties(intf, i, &dir, &num, &tipo, &maxp, &intv);
        if (tipo == kUSBInterrupt && dir == kUSBIn && !pin) pin = i;
        if (tipo == kUSBInterrupt && dir == kUSBOut && !pout) pout = i;
    }
    if (pout) { uint8_t led[3] = {0x01, 0x03, 0x06}; (*intf)->WritePipe(intf, pout, led, 3); } // LED jogador 1
    fprintf(stderr, "Controle conectado.%s\n", teste ? "" : " Enviando para o PC... (feche esta janela para parar)");
    uint8_t buf[32]; int falhas = 0;
    while (rodando && pin) {
        UInt32 len = sizeof buf;
        r = (*intf)->ReadPipe(intf, pin, buf, &len);
        if (r == kIOReturnAborted || r == kIOUSBPipeStalled || r == kIOUSBTransactionTimeout) {
            if (++falhas > 50) break; (*intf)->ClearPipeStallBothEnds(intf, pin); usleep(20000); continue; }
        if (r) break;
        falhas = 0;
        if (len < 14 || buf[0] != 0x00) continue;
        if (teste) {
            printf("botoes=%02x%02x LT=%3d RT=%3d LX=%6d LY=%6d RX=%6d RY=%6d\n", buf[3], buf[2], buf[4], buf[5],
                (int16_t)(buf[6] | buf[7] << 8), (int16_t)(buf[8] | buf[9] << 8), (int16_t)(buf[10] | buf[11] << 8), (int16_t)(buf[12] | buf[13] << 8));
            fflush(stdout);
        } else {
            pthread_mutex_lock(&trava); memcpy(estado, buf + 2, 12); pthread_mutex_unlock(&trava);
            enviar();
        }
    }
    fprintf(stderr, "Controle desconectado. Plugue de novo.\n");
    pthread_mutex_lock(&trava); memset(estado, 0, 12); pthread_mutex_unlock(&trava); // solta tudo no PC
    (*intf)->USBInterfaceClose(intf); (*intf)->Release(intf); (*dev)->USBDeviceClose(dev); (*dev)->Release(dev);
    return 1;
}

int main(int argc, char **argv) {
    signal(SIGINT, parar); signal(SIGTERM, parar); signal(SIGHUP, parar);
    int teste = argc > 1 && !strcmp(argv[1], "--teste");
    if (!teste) {
        if (argc < 2) { fprintf(stderr, "Uso: xbox360 <IP do PC> [porta]   ou   xbox360 --teste\n"); return 1; }
        memset(&destino, 0, sizeof destino); destino.sin_family = AF_INET;
        destino.sin_port = htons(argc > 2 ? atoi(argv[2]) : 45360);
        if (inet_pton(AF_INET, argv[1], &destino.sin_addr) != 1) { fprintf(stderr, "IP inválido: %s\n", argv[1]); return 1; }
        sock = socket(AF_INET, SOCK_DGRAM, 0);
        pthread_t t; pthread_create(&t, NULL, reenviar, NULL);
        fprintf(stderr, "Ponte do controle -> PC %s\n", argv[1]);
    }
    while (rodando) sessao(teste);
    if (sock >= 0) { memset(estado, 0, 12); enviar(); }
    return 0;
}
