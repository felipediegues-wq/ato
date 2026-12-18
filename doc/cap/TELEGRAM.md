# Acesso remoto pelo Telegram

Como ligar o acesso ao ATO de qualquer lugar — ver o aquário, receber alarme
no celular e parar o sistema em emergência. Sem abrir porta no roteador.

Leva uns 10 minutos, feito uma vez só.

---

## Por que Telegram e não "abrir no roteador"

O ESP32 só faz conexão **de saída**, como qualquer aparelho que acessa a
internet. Nada precisa ser liberado no roteador, e funciona mesmo que seu
provedor use CGNAT (o caso da maioria da fibra no Brasil, onde o IP público
não é seu e redirecionamento de porta simplesmente não funciona).

Como nada fica exposto, não existe a porta aberta que alguém possa varrer.
Quem manda comando é só o seu chat — qualquer outra pessoa que descubra o
bot consegue falar com ele, mas o firmware ignora.

---

## Passo 1 — criar o bot

No **celular**, no aplicativo do Telegram:

1. Busque por **@BotFather** (é o bot oficial, com selo azul).
2. Abra e toque em **Iniciar**.
3. Mande `/newbot`.
4. Ele pede um **nome**. Pode ser qualquer coisa: `Aquario Rejane`.
5. Ele pede um **usuário**, que precisa terminar em `bot` e ser único no
   mundo inteiro. Ex.: `ato_rejane_2026_bot`. Se der "Sorry, this username is
   already taken", invente outro.
6. Ele responde com o **token**, parecido com isto:

   ```
   7845139922:AAHx9kLmNoPqRsTuVwXyZ1234567890abcde
   ```

**Guarde esse token.** Quem tem ele controla o bot — trate como senha, não
mande para ninguém nem publique em foto de tela.

---

## Passo 2 — descobrir o seu chat_id

O token diz *qual bot*. O chat_id diz *com quem* ele pode falar. É o que
impede outra pessoa de mandar comando para o seu aquário.

1. Ainda no Telegram, busque pelo usuário que você acabou de criar
   (`ato_rejane_2026_bot`), abra a conversa e toque em **Iniciar**.
2. Mande qualquer mensagem, por exemplo `oi`.
3. No **computador**, abra o navegador e acesse este endereço, trocando
   `SEU_TOKEN` pelo token do passo 1:

   ```
   https://api.telegram.org/botSEU_TOKEN/getUpdates
   ```

   Repare que é `bot` colado no token, sem barra no meio.

4. A página mostra um texto assim:

   ```json
   {"ok":true,"result":[{"update_id":882105,"message":{"message_id":2,
   "from":{"id":5551234567,"is_bot":false,"first_name":"Rejane"},
   "chat":{"id":5551234567,"first_name":"Rejane","type":"private"},
   "date":1759400000,"text":"oi"}}]}
   ```

5. O número que interessa é o de dentro de **`"chat":{"id":`** — no exemplo,
   `5551234567`. Pode ser igual ao de `"from"`, numa conversa normal.

Se vier `{"ok":true,"result":[]}`, você ainda não mandou mensagem para o bot,
ou mandou antes de tocar em Iniciar. Mande de novo e recarregue a página.

---

## Passo 3 — gravar no firmware

Abra `src/main.cpp` no VS Code e procure o bloco **1b. TELEGRAM**, perto da
linha 50. Preencha as três linhas:

```cpp
#define TG_ATIVO      1                  // era 0
#define TG_TOKEN      "7845139922:AAHx9kLmNoPqRsTuVwXyZ1234567890abcde"
#define TG_CHAT_ID    "5551234567"
```

Pontos de atenção:

- **`TG_ATIVO` tem que virar 1.** Com 0, o firmware compila e funciona
  normalmente, só sem a parte remota.
- O **chat_id vai entre aspas**, mesmo sendo número.
- Nada de espaço sobrando dentro das aspas.

Grave e faça o upload (`Ctrl+Alt+U`, ou o ícone de seta na barra de baixo do
VS Code).

---

## Passo 4 — testar

Quando o ESP32 subir e conectar no WiFi, em uns 10 segundos chega no seu
Telegram:

> ATO no ar. Mande /ajuda para ver os comandos.

Se chegou, está pronto. Confira também na página web, aba **Sistema** →
**Acesso remoto**, que deve mostrar "ligado, respondendo".

---

## Comandos

| Comando   | O que faz |
|-----------|-----------|
| `/status` | Relatório completo: nível, temperatura, pH, vazão, estado das bombas e boias, alarmes |
| `/parar`  | **Emergência.** Desliga a bomba de reposição e a resistência e trava |
| `/voltar` | Libera a parada e rearma os alarmes |
| `/ajuda`  | Lista os comandos |

Os alarmes chegam sozinhos, não precisa perguntar. Chega uma mensagem quando
o problema aparece e outra quando normaliza.

---

## O que a parada faz, exatamente

`/parar` (ou o botão **Parar tudo** no painel web) corta:

- a **bomba de reposição** do sump;
- a **resistência** de aquecimento.

E **não** mexe na bomba de retorno — ela não é comandada pelo ATO, vai direto
na tomada. A circulação do aquário continua acontecendo, haja o que houver
com este controlador.

A parada **fica travada**. Não volta sozinha depois de um tempo, e sobrevive a
queda de energia: se faltar luz durante a parada, o ESP32 religa já parado. É
de propósito — se você parou o sistema de longe, foi porque viu algo errado, e
nada deve voltar a ligar antes de alguém olhar o aquário.

Para liberar: `/voltar` no Telegram, ou **Liberar** no painel, ou **Rearmar
alarme** na aba Sistema. Se a boia de nível alto ainda estiver acionada, o
sistema recusa e avisa — primeiro baixe o nível do sump.

---

## Quando alguma coisa não funciona

**Não chegou a mensagem de boot.**
Veja o monitor serial (`Ctrl+Alt+S` no VS Code, 115200 baud). Confira se o
WiFi conectou. Depois confira token e chat_id — um caractere trocado faz o
Telegram recusar em silêncio.

**A página diz "sem contato há N min" e o número só cresce.**
O ESP32 está sem internet, ou a verificação do certificado falhou. Para
descobrir qual dos dois, abra o monitor serial e observe.

**Suspeita de problema de certificado.**
O firmware já traz as duas raízes que o Telegram pode apresentar (Go Daddy
Root CA G2, que é a atual, e ISRG Root X1 da Let's Encrypt, que é para onde a
maioria dos serviços migrou). Se um dia o Telegram trocar para uma terceira,
dá para confirmar assim: abra `https://api.telegram.org` no Chrome, clique no
cadeado → Conexão segura → Certificado → aba **Caminho de certificação**. A
raiz é o nome do topo.

Para testar rapidamente se é isso, mude `TG_VERIFICAR_CERT` para `0` e
regrave. **Não deixe assim**: sem verificação, alguém no meio do caminho
consegue se passar pelo Telegram e mandar comando para o seu aquário. Serve
só para diagnóstico — confirmando que é o certificado, me peça a raiz nova.

**O bot responde a outra pessoa.**
Não responde. Qualquer um que descubra o nome do bot consegue mandar
mensagem, mas o firmware compara o chat_id e ignora o resto. O que essa
pessoa consegue é ocupar o canal; se acontecer, crie outro bot e apague o
antigo com `/deletebot` no BotFather.

---

## Uma coisa que vale saber

O Telegram é uma **janela**, não o cérebro. Toda a decisão de ligar e
desligar continua acontecendo dentro do ESP32, olhando os sensores. Se a
internet cair, se o Telegram sair do ar, se o token for revogado — o controle
do aquário segue funcionando igual. Você só perde a visão de fora.

É assim de propósito, e é por isso que o acesso remoto não precisa ser
confiável para o aquário estar seguro.
