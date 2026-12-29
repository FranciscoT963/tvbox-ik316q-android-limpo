# Problemas comuns

| O que acontece | O que fazer |
|---|---|
| "A placa não respondeu em modo FEL" | Desconecte, segure o botão, ligue a USB, conte 3 segundos e solte. Confira se o driver do `1F3A EFE8` é o **WinUSB** |
| Aparece o logotipo ou o Android na TV em vez do modo FEL | O botão não pegou. Desconecte e repita |
| O programa para com "err" várias vezes | Troque o cabo ou a porta, sem usar hub, e religue em modo FEL |
| O antivírus bloqueou um programa de `bin/` | Pode ser alarme falso, porque são programas sem assinatura. Não desligue o antivírus: leia o código e recompile com `src/compilar.sh` |
| "Mapa de partições diferente" ou "drivers diferentes" | Sua placa não é igual à testada. **Pare aqui** |
| "eMCP diferente do copiado" | O modelo da memória é outro. **Pare aqui** |
| O Windows oferece formatar um disco | Clique em **Cancelar** |
| Parou no meio da gravação | Não inicie a TV Box. Religue em modo FEL e rode `4-GRAVAR.bat` de novo |

## Para interromper o backup sem travar a placa
Crie um arquivo vazio chamado `PARAR` dentro da pasta `dados`. O programa termina o bloco atual e para. Apague o arquivo antes de continuar. Fechar a janela no meio de uma leitura pode travar o modo FEL até religar a placa.

## Gravou, mas não inicia
1. Espere 10 minutos no primeiro início.
2. Tente outra porta USB ou a fonte original. Não ligue a fonte e a USB do PC ao mesmo tempo.
3. O modo FEL não depende do que está gravado, então o botão deve continuar funcionando. Rode `4-GRAVAR.bat` de novo.
4. Em último caso, `VOLTAR-AO-ORIGINAL.bat` regrava o sistema do seu backup. **Nunca foi testado em uma placa** e traz o vírus de volta.

## O controle remoto não funciona
O sistema traz um programa para controles com código infravermelho `fe01`. Outros modelos podem precisar de adaptação. Um teclado USB serve enquanto isso.
