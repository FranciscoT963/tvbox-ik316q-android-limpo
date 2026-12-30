# Android limpo na TV Box IK316Q-EMCP_V4.1 (Allwinner H313/H616)

Troque o Android de fábrica **com vírus** por um **Android 11 TV (LineageOS 18.1)**, usando só um PC com Windows e um cabo USB. Não precisa de cartão microSD, solda nem PhoenixSuit.

> **Leia antes.** Funcionou em **uma única placa**. O processo **apaga tudo** e pode inutilizar o aparelho. Você faz por sua conta e risco, sem garantia.

*English: replaces the malware-infected factory Android on the IK316Q-EMCP_V4.1 TV box with a clean Android 11 TV over USB FEL, keeping the factory boot and vendor partitions. Tested on a single unit; it refuses boards whose partition map differs.*

## Serve para a minha TV Box?

Abra a TV Box e confira o texto impresso na placa:

| Item | Precisa ser |
|---|---|
| Placa | `IK316Q-EMCP_V4.1` |
| Processador | Allwinner H313/H616 (no Windows, USB `1F3A:EFE8`) |
| Memória | 1 GB de RAM e 8 GB de armazenamento |
| Android de fábrica | 10 por dentro, mesmo que a tela diga 14 |

Os programas conferem o chip, o tamanho da memória, o mapa de partições e os drivers. **Se algo for diferente, eles param. Não tente contornar.**

## O que funcionou

| Item | Resultado |
|---|---|
| Início do Android 11 TV e imagem no HDMI | ✅ |
| Controle remoto original | ✅ |
| Wi-Fi, rede por cabo, Bluetooth e vídeo em HD | ❔ não testado |
| Aplicativos de streaming | ❔ não testado |
| Voltar ao sistema de fábrica | ❔ testado só no PC |

O sistema **não tem Play Store**; os aplicativos entram por APK.

## O que você precisa

- PC com Windows 10 ou 11 de 64 bits e **cerca de 25 GB livres**
- [Python 3.9 ou mais novo](https://www.python.org/downloads/) (marque **Add python.exe to PATH** ao instalar)
- [Zadig](https://zadig.akeo.ie/), para o driver USB
- Cabo USB-A Macho para USB-A Macho 2.0 para ligar a porta OTG da placa ao PC
- Um palito, para o botão no fundo da entrada AV (áudio)

## Passo a passo

Baixe este projeto em **Code → Download ZIP** e extraia numa pasta curta, como `C:\tvbox`.

### 1. Prepare o PC
Dê dois cliques em **`1-PREPARAR.bat`**. Ele confere os programas e baixa o Android 11 TV (390 MB) da página do autor.

### 2. Coloque a placa em modo FEL
1. Desligue tudo da placa: HDMI, rede, pendrive e fonte.
2. **Segure o botão** no fundo da entrada AV com o palito.
3. Ligue a USB no PC, conte **3 segundos** e solte.

**Só na primeira vez**, instale o driver: abra o Zadig, marque **Options → List All Devices**, escolha o aparelho com o ID **`1F3A EFE8`**, selecione **WinUSB** e clique em **Install Driver**. Confira bem o ID: trocar o driver de outro aparelho faz ele parar de funcionar.

### 3. Faça o backup
Dê dois cliques em **`2-BACKUP.bat`**. Ele só lê a placa e pode levar **várias horas**. Se parar, religue a placa em modo FEL e rode de novo: ele continua de onde estava.

Copie `dados\emmc.img` para outro disco. **Nunca publique esse arquivo:** ele contém seus dados e o vírus.

### 4. Monte o sistema
Dê dois cliques em **`3-MONTAR.bat`**. Ele junta o Android novo com os drivers do **seu** backup e testa tudo no PC. A placa não é usada.

### 5. Grave
Coloque a placa de novo em modo FEL, só com a USB ligada, e abra **`4-GRAVAR.bat`**. Digite `GRAVAR` para confirmar. Leva cerca de 30 minutos, mais a conferência.

**Não mexa no cabo até aparecer `PRONTO: 100% gravado e conferido`.** Se parar antes, não inicie a TV Box: religue em modo FEL e rode de novo.

### 6. Ligue na TV
Desconecte a USB, ligue o HDMI e alimente a placa **sem apertar o botão**. O primeiro início pode levar **10 minutos**.

Deu problema? Veja [docs/problemas.md](docs/problemas.md).

## Depois de instalar

- **Troque as senhas** que você usou no sistema antigo e [remova a TV Box da sua conta Google](https://myaccount.google.com/device-activity).
- Prefira uma rede Wi-Fi de convidados e não use sua conta principal nela.
- O sistema tem **root**: recuse pedidos que não reconheça e não ative o suporte remoto nas configurações Phh/Treble.
- Instale APKs só de fontes oficiais.

## Quanto dá para confiar?

- O Android vem do projeto [redone-ro01-androidtv11](https://github.com/soyjoao/redone-ro01-androidtv11), de um desenvolvedor independente. Procuramos os sinais do vírus de fábrica e não achamos nenhum, mas **não auditamos o código**.
- `boot`, `recovery` e `vendor` continuam sendo os de fábrica. Não achamos sinais do vírus conhecido no `boot`; isso **não garante** que essas partes estejam limpas.
- O vírus encontrado está descrito em [docs/virus.md](docs/virus.md).

## Outras placas

Este projeto só foi testado em uma `IK316Q-EMCP_V4.1`. Os programas recusam placas diferentes de propósito, porque uma gravação incompatível pode deixar a TV Box sem imagem, sem Wi-Fi ou sem iniciar.

| Sua placa | Serve? |
|---|---|
| `IK316Q-EMCP_V4.1` com o mesmo sistema de fábrica | Deve funcionar, mas só foi testado em uma |
| A mesma placa, com outra versão de fábrica ou outro tamanho de memória | Os programas provavelmente vão recusar |
| Outra placa H313/H616 com Android 10 de fábrica | Não sem adaptar o código e testar |
| Outro processador (Rockchip, Amlogic etc.) | Não |

**Sua TV Box foi recusada?** Abra uma **Issue** com o texto impresso na placa, o tamanho da memória e a mensagem de erro. **Não envie o backup nem partes dele:** ele contém seus dados pessoais e pode conter vírus. Um modelo novo só entra na lista depois que alguém testar nele.

## Perdi os drivers e não tenho backup

Os drivers pertencem à Allwinner e aos demais fabricantes, por isso **não são distribuídos aqui**. Não encontramos uma página oficial com os desta placa. O que você pode fazer:

1. **Procure um backup antigo.** Se tiver o de fábrica, siga o passo a passo normal com ele.
2. **Peça o firmware ao vendedor ou à marca** da TV Box, informando o texto impresso na placa.
3. **Use o backup de outra placa igual**, sua ou de alguém de confiança:
   1. Faça os passos 1, 2 e 3 do passo a passo na placa com problema. O backup dela é obrigatório, mesmo estragado.
   2. Copie o backup de fábrica da outra placa para a pasta `dados`, com o nome `outra-placa.img`.
   3. No lugar do `3-MONTAR.bat`, abra **`RECUPERAR-DRIVERS.bat`** e depois continue no `4-GRAVAR.bat`.

> A opção 3 **nunca foi testada em uma placa**, só no PC. Ela exige que a tabela de partições e o `boot` das duas placas sejam iguais, e para se não forem. Se você apagou a memória inteira, ela não resolve.

**Cuidado:** um backup completo contém os dados pessoais do dono e pode conter vírus. Não o publique nem o peça em Issues. Firmwares de fóruns e sites de terceiros não são oficiais, e não verificamos nenhum deles.

## Para quem quer entender

- [docs/como-funciona.md](docs/como-funciona.md): o método, os limites e o que não deu certo
- [`src/`](src): código dos programas de `bin/`; `src/compilar.sh` recompila
- [`tvbox.py`](tvbox.py): o programa por trás dos atalhos

## Créditos

- [soyjoao/redone-ro01-androidtv11](https://github.com/soyjoao/redone-ro01-androidtv11): o Android 11 TV usado aqui
- [renatoconstanciofilho/mibox-falsa-android-limpo](https://github.com/renatoconstanciofilho/mibox-falsa-android-limpo): mostrou que o método funciona numa placa parecida
- [linux-sunxi/sunxi-tools](https://github.com/linux-sunxi/sunxi-tools): comunicação FEL (commit `2549daa`)
- LineageOS, TrebleDroid/phhusson e [libusb](https://libusb.info/) (LGPL-2.1, incluída nos programas de `bin/`)

Os programas e o guia foram feitos com ajuda do Claude, da Anthropic. Este projeto não distribui o sistema de fábrica, os drivers nem amostras do vírus. Código sob a [GPL-2.0](LICENSE).
