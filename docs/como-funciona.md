# Como funciona

1. **Modo FEL.** Com o botão apertado, o processador não inicia o Android e aceita comandos pela USB.
2. **Leitura.** `emmc-ler.exe` envia um programa pequeno para a memória interna do chip. Ele lê o eMCP e devolve os blocos com soma de verificação. Não contém comando de escrita.
3. **Montagem.** `tvbox.py` põe `system` e `product` do Android 11 dentro da partição `super` do seu backup. `vendor` e a tabela de partições não mudam.
4. **Gravação.** `emmc-android.exe` grava só os blocos que mudam, com um bloco de teste primeiro. O programa que roda na placa recusa endereços depois do fim da `super`, exceto os 4 MiB iniciais da área de dados.
5. **Primeiro início.** O começo da área de dados fica zerado, e o Android a formata sozinho.

O carregador, `boot` e `recovery` **não estão na lista de blocos gravados**.

## Mapa exigido (setores de 512 bytes)

| Item | Valor |
|---|---|
| eMCP | 14.942.208 setores |
| `super` | início 237.568, tamanho 4.194.304 |
| `UDISK` (dados) | início 6.615.040 |

## O que os testes cobrem
- O código que roda na placa é idêntico, byte a byte, ao usado na placa testada.
- `3-MONTAR.bat`, com o backup daquela placa, gera a mesma imagem que iniciou nela.
- Os atalhos foram criados depois da instalação. **A sequência completa por eles ainda não foi repetida em uma placa.**
- Na instalação original, a placa já tinha uma gravação parcial do Armbian. Por isso, também regravamos o carregador e o `boot` a partir do backup.

## O que não deu certo
- **Iniciar o Armbian por pendrive via FEL:** a placa travou três vezes ao executar o SPL do U-Boot. A causa não foi descoberta.
- **Firmware de fórum:** existe um com o nome da placa, mas não foi baixado nem testado.

## Limites conhecidos
- Restos dos dados antigos podem continuar na memória até serem sobrescritos. **Não venda a placa achando que os dados foram apagados com segurança.**
- As áreas `boot0` e `boot1` do eMCP não são copiadas nem alteradas.
