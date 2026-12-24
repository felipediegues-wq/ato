# Registro histórico no Supabase

Como fazer o ESP32 gravar o histórico do aquário numa tabela Postgres na
nuvem, para consultar com SQL e desenhar no Grafana.

Leva uns 30 minutos. Plano gratuito, sem cartão.

---

## O que fica onde

| | Telegram | Supabase |
|---|---|---|
| Ver agora, alarmes, `/parar` e `/voltar` | sim | — |
| Histórico para gráfico | — | sim |
| Sentido do dado | nos dois sentidos | **só escrita** |

O ESP32 **nunca lê comando do Supabase**. Ele só insere linhas. Se o banco
virasse via de comando, uma linha num banco passaria a poder desligar seu
aquecedor — e seriam dois caminhos de comando para proteger em vez de um.

---

## Por que Supabase e não InfluxDB

Já que você perguntou das duas: o InfluxDB Cloud é melhor ferramenta de série
temporal, mas o plano gratuito **guarda 30 dias**. Isso corta justamente o
caso que motivou o medidor de vazão — rotor sujando é tendência de meses.

O Supabase não expira por tempo, só por tamanho. Medi com 90 dias de dados
sintéticos: **3,8 MB para 25.921 linhas**, ou 150 bytes por linha com índice.
Os 500 MB do plano gratuito comportam cerca de 3,5 milhões de linhas — no
intervalo de 5 minutos, **uns 33 anos**. No de 1 minuto, 7 anos.

---

## Passo 1 — criar o projeto

1. Entre em <https://supabase.com> e crie a conta.
2. **New project**. Nome `aquario`, região **South America (São Paulo)** se
   estiver na lista — menos latência, e o dado fica no Brasil.
3. Ele gera uma senha de banco de dados. **Guarde** — você vai precisar dela
   para ligar o Grafana depois.
4. Espere uns dois minutos enquanto o projeto sobe.

---

## Passo 2 — criar a tabela

No menu lateral, **SQL Editor** → **New query**.

1. Cole o conteúdo de **01-tabela.sql** e rode (`Ctrl+Enter`).
2. Abra outra query, cole **02-seguranca.sql** e rode.

O segundo script é o que importa. Ele deixa a tabela assim:

| Operação | A chave que está no ESP32 consegue? |
|---|---|
| INSERT | **sim** |
| SELECT | não |
| UPDATE | não |
| DELETE | não |

Testei isso num Postgres 16 de verdade antes de te entregar, não é só a
intenção do código. O resultado do script confirma na tela: `rls_ligada = t`
e uma única política, de INSERT.

**Por que isso importa:** a chave vai gravada no firmware, dentro de uma
caixa na sua casa. Se alguém extrair a chave do ESP32, o pior que consegue é
escrever linhas falsas. Não lê seu histórico, não apaga nada, não alcança o
resto do banco.

Você continua lendo tudo normalmente — o painel do Supabase e o Grafana
entram pela conexão Postgres direta, que não passa por essas políticas.

---

## Passo 3 — pegar o endereço e a chave

Menu **Project Settings** (engrenagem) → **API**:

- **Project URL** — algo como `https://abcdefghijklm.supabase.co`
- **Project API keys → `anon` `public`** — uma chave longa começando em `eyJ`

> Pegue a **anon**, nunca a **service_role**. A service_role ignora todas as
> políticas de segurança: com ela, as quatro linhas da tabela acima viram
> "sim". Ela não deve sair do seu computador.

---

## Passo 4 — gravar no firmware

Em `src/main.cpp`, bloco **1c. REGISTRO HISTORICO**:

```cpp
#define LOG_DESTINO   2                  // 2 = Supabase

#define SB_URL        "https://abcdefghijklm.supabase.co"
#define SB_TABELA     "aquario"
#define SB_ANON       "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9..."
```

Atenção na URL: **sem barra no final**. O firmware monta
`SB_URL + "/rest/v1/" + SB_TABELA`, e uma barra sobrando viraria `//rest` e
daria 404.

Grave e suba. O primeiro envio sai uns 8 segundos depois do boot.

---

## Passo 5 — conferir

No Supabase, menu **Table Editor** → tabela `aquario`. As linhas começam a
aparecer.

Na página web do ATO, aba Sistema → Registro histórico: "Linhas gravadas"
sobe e "Último envio" mostra `agora há pouco`.

---

## As consultas

O arquivo **03-consultas.sql** traz oito prontas, todas testadas contra 90
dias de dados. As duas que respondem as perguntas do projeto:

**O rotor está sujando?** Média diária de vazão. No meu teste com uma queda
sintética, a consulta mostrou a descida de 98% para 85% ao longo dos 90 dias
— exatamente o que você quer enxergar semanas antes do alarme disparar.

**O ESP32 aguenta a longo prazo?** Média diária de `heap_kb`. Estável por
semanas significa que o WROOM-32 dá conta e não precisa trocar de placa.
Descendo devagar é fragmentação de heap.

As outras: estabilidade de temperatura, horas de aquecedor por dia, ciclos de
reposição por dia, histórico de alarmes, buracos no registro e tamanho da
tabela.

---

## Ligar o Grafana (opcional)

O Grafana Cloud gratuito guarda só 14 dias de métrica própria — mas isso
**não te atinge aqui**, porque o dado mora no Supabase e o Grafana só
consulta. Você fica com retenção de anos e os painéis do Grafana.

1. Crie conta em <https://grafana.com> (plano gratuito).
2. **Connections → Add new connection → PostgreSQL**.
3. No Supabase, **Project Settings → Database → Connection string**, modo
   **Session**. De lá saem host, porta, banco e usuário.
4. Senha: a que você guardou no passo 1.
5. **TLS/SSL Mode**: `require`.
6. Salve e teste.

Daí em diante é a pilha que você já opera no trabalho — só que o coletor é o
ESP32 em vez do Telegraf.

---

## Quando alguma coisa não funciona

**Página mostra falhas e nenhuma linha aparece.**
Olhe o monitor serial (`Ctrl+Alt+S`, 115200). O firmware imprime o código
HTTP:

| Código | O que é |
|---|---|
| `401` | Chave errada, ou colada pela metade |
| `404` | URL ou nome da tabela errado — confira a barra no fim da URL |
| `400` | Coluna faltando: o `01-tabela.sql` não rodou inteiro |
| `403` | A política de INSERT não foi criada — rode o `02-seguranca.sql` |
| `-1` | Não conectou: WiFi fora, ou certificado |

**Certificado.** O firmware traz quatro raízes — Amazon Root CA 1, GTS Root
R1, DigiCert Global Root G2 e ISRG Root X1, todas válidas até 2035 ou depois.
Elas cobrem AWS, Google, DigiCert e Let's Encrypt, que é onde o Supabase pode
estar hospedado conforme a região. Não deveria dar problema de certificado em
nenhuma.

**O projeto pausou.**
Projeto gratuito pausa depois de **uma semana sem atividade**. Escrevendo a
cada 5 minutos isso nunca acontece — mas se o aquário ficar desligado numa
viagem longa, você despausa na mão pelo painel.

---

## Sobre os buracos no histórico

Se a internet cair, as amostras daquele período **se perdem** — não ficam em
fila para enviar depois. A consulta 7 do arquivo de SQL lista esses buracos,
para você não confundir falta de dado com aquário parado.

Para tendência de meses isso é irrelevante. Se um dia precisar de histórico
sem falhas, aí entra cartão SD no ESP32 com envio posterior — e isso sim pede
PSRAM, ou seja, a conversa de trocar de placa.

---

## Não deixar o projeto ser pausado

O plano gratuito pausa um projeto com pouca atividade. E "pouca" não é
"nenhuma": a documentação do Supabase diz que um projeto pode ser pausado
**mesmo em uso**, se as consultas forem poucas, e que *algumas requisições
ao banco por dia* costumam bastar para evitar.

Isso tem uma consequência prática: **uma batida por dia fica na margem.**
O agendamento do GitHub Actions roda de 6 em 6 horas justamente por isso —
quatro por dia, não uma. O arquivo é `.github/workflows/manter-acordado.yml`.

> O GitHub desativa agendamentos em repositório público que fica ~60 dias
> sem commits, e avisa por e-mail antes. Se acontecer, a aba Actions
> reativa num clique.

### Como saber se pausou de verdade

Pelo próprio histórico do Actions. Projeto pausado não responde, então a
batida **falha** e o GitHub manda e-mail. Se as execuções estão todas
verdes, o projeto não pausou — o que você viu foi aviso, não pausa.

### Encher o banco enquanto o ESP32 está na bancada

`scripts/simular.py` grava amostras realistas pela mesma função
`registrar_amostra` que o firmware usa, com o mesmo token. Serve para dar
movimento ao banco e para encher os gráficos sem esperar dias.

```bash
python3 scripts/simular.py --uma                  # uma amostra e sai
python3 scripts/simular.py --continuo             # uma por minuto
python3 scripts/simular.py --continuo --veloc 10  # 10 min simulados por minuto
```

As credenciais saem de `scripts/.env` (que está no `.gitignore`); a URL e a
chave anônima ele pega sozinho do `config.js`, então o arquivo só precisa
do token:

```
SB_TOKEN=<o mesmo SB_TOKEN do firmware>
```

Toda amostra dele vai com `estado = 'SIMULADO'`. É assim que se separa
teste de dado real, e é assim que se apaga depois:

```sql
select count(*) from aquario where estado = 'SIMULADO';
delete from aquario where estado = 'SIMULADO';
```

Apague antes de começar a confiar nos gráficos: dado simulado misturado com
dado real é pior do que gráfico vazio, porque parece certo.

## Voltar para a planilha

Se quiser desistir do Supabase, é uma linha:

```cpp
#define LOG_DESTINO   1     // 1 = Google Sheets, 2 = Supabase, 0 = desligado
```

Os dois caminhos continuam no firmware e ambos foram compilados e testados.
