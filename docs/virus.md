# O vírus encontrado

Uma TV Box analisada, com sistema compilado em 13/11/2024. O vírus principal fica na partição **system**, então restaurar os padrões de fábrica não o remove.

| Pacote | Origem | O que vimos | SHA-256 do APK |
|---|---|---|---|
| `com.android.netservice` | de fábrica, com permissões de sistema | Falava com servidores remotos e instalou programas sozinho | `0754d097dc9e3ed0ff63114ab475341242097e26ef6ef81aaae8d0ec093b92b2` |
| `com.lssa.service` | instalado sozinho | Baixou e instalou os dois abaixo | `a0113e5c2670c118067568f3cf24871f747efb98f08771baca8652b51b133a49` |
| `com.hopper.rsshub.stb` | instalado sozinho | Contém SDK de proxy residencial (Bright Data/Luminati), que estava ativo | `5cffd887f23079340112452760cd9ae82f66d9be940894c665c563738dae9668` |
| `com.core.rss` | instalado sozinho | Túnel de proxy | `d070fd928b8ae06e6532232904c6bbac0bdc21ce078e90295c5c1cbc11de5e97` |
| `com.android.domain` | encontrado junto | Pode instalar e remover programas sem perguntar | `5b029abe4ad2cd6dfa18064899b50190e00ce0f50bac57cbd849502ab3108f30` |
| `com.soft.backup` | encontrado junto | Mesma origem de download | `6c20d5a3981599395bb16e19adea814e212f8e14a78055e328a10e564006540c` |

Na prática, um **proxy residencial** deixa terceiros usarem a sua internet. O tráfego deles sai com o seu endereço IP.

## Servidores (não acesse)

```
business.dnsyc[.]top
heartbeat.dnsyc[.]top
file.tickvid[.]com
135.148.233[.]189:38513
40.160.11[.]26:38513
40.160.14[.]149:38513
40.160.68[.]219:38513
```

## Outros sinais
- A tela informa Android 14, mas o sistema é o 10, com correções de segurança de dezembro de 2019.
- Há um serviço de root (`qw`) no sistema.

## Limites
Foi uma análise do conteúdo da memória, em um só aparelho. Podem existir outras partes maliciosas que não identificamos. Um caso parecido, com o mesmo `com.android.netservice`, está em [mibox-falsa-android-limpo](https://github.com/renatoconstanciofilho/mibox-falsa-android-limpo).
