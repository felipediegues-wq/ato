# Registro histórico na planilha do Google

Como fazer o ESP32 gravar uma amostra por intervalo numa planilha, para ver
tendência de temperatura, nível e vazão ao longo das semanas.

Leva uns 15 minutos, feito uma vez só. Tudo gratuito, dentro da conta Google
que você já tem.

---

## Por que planilha e não um banco

Porque não exige nada ligado em casa. O ESP32 faz um POST de saída a cada N
minutos e o Google guarda. Para dado de tendência de aquário — uma amostra a
cada 5 minutos — a planilha dá conta com folga e já traz o gráfico pronto.

Se um dia virar volume de verdade, o caminho natural é trocar o destino do
POST por um endpoint seu. O firmware não muda, só a URL.

---

## Passo 1 — criar a planilha

1. Abra <https://sheets.new> (cria uma planilha em branco).
2. Dê um nome: **ATO histórico**.

Não precisa criar aba nem cabeçalho — o script faz isso sozinho na primeira
gravação.

---

## Passo 2 — colar o script

1. Na planilha, menu **Extensões → Apps Script**.
2. Apaga o `function myFunction() {}` que vem de exemplo.
3. Cole todo o conteúdo do arquivo **Codigo.gs**.
4. Na linha 16, troque o token por um texto seu:

   ```javascript
   const TOKEN = 'aquario-rejane-4417';
   ```

   Pode ser qualquer coisa. É o que impede alguém que descubra a URL de
   escrever lixo na sua planilha.

5. Salve (ícone de disquete, ou `Ctrl+S`).

### Teste antes de publicar

Ainda no editor, escolha a função **testar** na lista ao lado do botão
Executar e clique em **Executar**.

Na primeira vez o Google pede autorização: **Revisar permissões** → escolha
sua conta → aparece "O Google não verificou este app" → **Avançado** → **Ir
para (nome do projeto)** → **Permitir**.

Esse aviso é esperado: o app é seu, não passou por revisão do Google porque
não precisa — ele só mexe na sua própria planilha.

Volte para a planilha. Deve existir uma aba **dados** com o cabeçalho em
negrito e uma linha de teste. Se chegou aqui, o script está certo.

---

## Passo 3 — publicar como aplicativo da web

No editor do Apps Script:

1. Botão **Implantar** (azul, canto superior direito) → **Nova implantação**.
2. Clique na engrenagem ao lado de "Selecione o tipo" → **App da Web**.
3. Preencha:
   - **Descrição**: `ATO v1`
   - **Executar como**: **Eu** (seu e-mail)
   - **Quem pode acessar**: **Qualquer pessoa**
4. **Implantar**.
5. Copie a **URL do app da Web**. Ela termina em `/exec`:

   ```
   https://script.google.com/macros/s/AKfycbx.../exec
   ```

**"Qualquer pessoa" assusta, mas está certo.** O ESP32 não tem como fazer
login no Google — não há onde guardar credencial com segurança num
microcontrolador. Quem protege é o token: sem ele, o script recusa. A URL em
si já é um segredo longo e aleatório.

Mesmo assim, o pior caso é alguém com a URL **e** o token escrever linhas
falsas na planilha. Não dá acesso ao aquário nem ao resto da sua conta: o
script só sabe fazer `appendRow` nessa planilha.

> Toda vez que você mudar o `Codigo.gs`, precisa **Implantar → Gerenciar
> implantações → editar (lápis) → Versão: Nova versão → Implantar**. Só
> salvar não atualiza o que está publicado. É o tropeço mais comum aqui.

---

## Passo 4 — gravar no firmware

Abra `src/main.cpp` e procure o bloco **1c. REGISTRO HISTORICO**, logo abaixo
do bloco do Telegram:

```cpp
#define LOG_ATIVO     1                  // era 0
#define LOG_URL       "https://script.google.com/macros/s/AKfycbx.../exec"
#define LOG_TOKEN     "aquario-rejane-4417"
```

O `LOG_TOKEN` tem que ser **exatamente** igual ao `TOKEN` do `Codigo.gs` —
sem espaço sobrando, com as mesmas maiúsculas.

Grave e suba o firmware.

---

## Passo 5 — conferir

O primeiro envio sai cerca de 8 segundos depois do boot, e depois a cada
intervalo configurado.

- **Na planilha**: a aba `dados` começa a receber linhas.
- **Na página web**, aba Sistema → Registro histórico: "Linhas gravadas"
  sobe e "Último envio" mostra `agora há pouco`.

O intervalo é ajustável pela própria página, de 1 a 60 minutos, sem
regravar firmware. O padrão é 5.

---

## O gráfico

Na planilha, selecione as colunas que interessam e **Inserir → Gráfico**.
Para temperatura ao longo do tempo: colunas `data_hora` e `temperatura_C`,
tipo "Linha".

Vale um gráfico separado para `vazao_%` — é nele que a sujeira no rotor
aparece como uma descida lenta ao longo de semanas, muito antes do alarme
disparar. Esse era o motivo original do medidor de vazão.

---

## O que cada coluna guarda

| Coluna | O que é |
|---|---|
| `data_hora` | Carimbo do servidor do Google, fuso da planilha |
| `nivel_%` | Nível do sump, 0 a 100 |
| `distancia_mm` | Leitura crua do ultrassônico, útil para conferir calibração |
| `temperatura_C` | Vazio se o sensor estiver fora do ar |
| `pH` | Vazio se o monitoramento estiver desligado |
| `vazao_L/h` e `vazao_%` | Vazão do retorno e quanto é da referência |
| `bomba`, `aquecedor` | Estado das saídas no momento da amostra |
| `boia_alta`, `reservatorio` | Estado das boias |
| `estado`, `alarme` | O que o controlador estava fazendo |
| `memoria_livre_kB` | Memória do ESP32 — é esta coluna que mostra se há vazamento |

Essa última coluna responde justamente a dúvida do hardware: se ela ficar
estável por semanas, o ESP32 atual dá conta. Se descer devagar, é
fragmentação de heap e aí a conversa de trocar de placa volta — com dado,
não por precaução.

---

## Limites e cotas

A cota gratuita do Apps Script é de 20.000 execuções por dia. Com uma amostra
a cada 5 minutos são 288 por dia — menos de 2% do limite. Mesmo a cada minuto
seriam 1.440, ainda tranquilo.

O script apaga as linhas mais antigas acima de 50.000 (ajustável em
`MAX_LINHAS`), o que dá uns 170 dias no intervalo de 5 minutos. É para a
planilha não ficar lenta de abrir no celular.

---

## Quando alguma coisa não funciona

**Nenhuma linha chega, e a página mostra falhas.**
No editor do Apps Script, menu **Execuções** (ícone de relógio na barra
lateral). Se não aparece execução nenhuma, o ESP32 não está chegando no
Google — veja o monitor serial. Se aparece com erro, a mensagem está ali.

**Aparece execução, mas sem linha na planilha.**
Quase sempre é o token diferente entre o `Codigo.gs` e o firmware. O script
responde "token invalido" e devolve 200, então o ESP32 acha que deu certo.
Confira os dois, caractere por caractere.

**Funcionava e parou depois de você editar o script.**
Faltou reimplantar. Veja o aviso no passo 3.

**Erro HTTP no monitor serial.**
`HTTP 302` significa que o redirecionamento não foi seguido — não deveria
acontecer, o firmware já trata. `HTTP -1` é falha de conexão ou de
certificado. O firmware traz as quatro raízes do Google Trust Services
(R1 a R4, todas válidas até 2036), então certificado é improvável.

---

## Uma observação sobre a hora

O carimbo de data e hora é feito **pelo servidor do Google**, não pelo ESP32
— ele não tem relógio de bateria e perderia a hora a cada queda de energia.
Como o envio é imediato, a diferença é menor que um segundo.

A consequência: se a internet cair, as amostras daquele período **se perdem**,
não ficam em fila para enviar depois. Para dado de tendência isso é
aceitável; se um dia precisar de histórico sem buracos, aí entra cartão SD no
ESP32 com envio posterior — e isso sim pede PSRAM.
