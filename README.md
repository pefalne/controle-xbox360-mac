# controle-xbox360-mac

[![CI](https://img.shields.io/github/actions/workflow/status/pefalne/controle-xbox360-mac/ci.yml?branch=main&label=CI)](https://github.com/pefalne/controle-xbox360-mac/actions/workflows/ci.yml)

Usa um **controle de Xbox 360 com fio** plugado no Mac para jogar no **PC com Windows** pela rede (Moonlight + Sunshine + Tailscale).

Fiz isso porque o macOS 12 não reconhece o controle de 360 com fio e o kext antigo (360Controller) não funciona mais. Aqui o Mac lê o controle direto pelo USB, em modo usuário (sem kext e sem desligar o SIP), e manda os botões para o PC. No Windows, um receptor cria um controle Xbox virtual (ViGEmBus), e o jogo vê um controle normal.

```
[controle 360] --USB--> [Mac: xbox360] --UDP 45360 (Tailscale)--> [PC: receptor.pyw] --> controle virtual
                         [Mac: Moonlight] <------- imagem e som ------- [PC: Sunshine]
```

## O que tem aqui

| Arquivo | Onde roda | O que faz |
|---|---|---|
| `xbox360.c` | Mac | Lê o controle (045e:028e) pelo IOKit e envia 20 bytes por pacote UDP |
| `Controle no PC.command` | Mac | Dois cliques: pede o IP do PC na primeira vez, compila se precisar, abre o Moonlight e liga a ponte |
| `pc/receptor.pyw` | PC | Recebe os pacotes e aperta os botões num controle Xbox 360 virtual |
| `pc/INSTALAR NO PC.bat` | PC | Instala Python, vgamepad, ViGEmBus e Sunshine, libera a porta só para o Tailscale e liga o receptor junto com o Windows |

## Como usar

**No PC (uma vez):** copie a pasta `pc` e dê dois cliques em `INSTALAR NO PC.bat`. Depois abra `https://localhost:47990` e crie o usuário do Sunshine.

**No Mac:**

1. Instale o Tailscale no Mac e no PC (mesma conta) e o Moonlight no Mac.
2. Ferramentas de linha de comando: `xcode-select --install` (só para compilar).
3. Plugue o controle e dê dois cliques em `Controle no PC.command`.
4. Na primeira vez ele pede o IP do PC no Tailscale (começa com `100.`). O IP fica salvo em `ip-do-pc.txt`, que **não vai para o Git**.

Para ver se o controle está sendo lido, sem rede:

```sh
make && ./xbox360 --teste
```

## Detalhes

- **Pacote:** `"X360"` + sequência (4 bytes) + o relatório do controle (12 bytes: botões, gatilhos e analógicos, no mesmo formato do XInput).
- **Internet perde pacote:** o Mac reenvia o estado a cada 40 ms, e o PC descarta pacotes atrasados pela sequência.
- **Segurança:** o firewall do PC só aceita a porta 45360 vindo da faixa do Tailscale (`100.64.0.0/10`).
- **Não atrapalha o controle do PC:** o controle virtual só existe enquanto o Mac manda sinal. Os botões são soltos depois de 1 s sem sinal e o controle some depois de 10 s.
- **Chrome:** o Chrome segura o controle para a API de Gamepad. O script avisa e oferece fechar.

## Limites

- Só o controle de 360 **com fio**. O sem fio usa outro receptor USB.
- Testado num Mac Intel com macOS 12 jogando num PC com Windows.
- Sem vibração por enquanto.

## Licença

MIT
