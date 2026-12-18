# Gráficos no Grafana

O Supabase guarda o histórico; o Grafana desenha. São dois serviços
separados e gratuitos, e o Grafana só **lê** — ele nunca escreve nada no
banco, nem manda comando nenhum para o ESP32.

Pré-requisito: o capítulo do Supabase já concluído, com a tabela `aquario`
recebendo amostras. Sem dado gravado, o painel abre vazio e você não
consegue conferir se acertou a conexão.

## Criar a conta

Vá em **grafana.com** e crie uma conta gratuita. Ela gera para você uma
instância própria, com endereço no formato
`https://SEUNOME.grafana.net`.

Na primeira entrada o Grafana faz algumas perguntas sobre o que você
pretende monitorar e oferece instalar integrações prontas. **Pule tudo.**
Nenhuma delas serve aqui — o que você precisa é de uma fonte de dados
PostgreSQL, que se adiciona à mão no passo seguinte.

> **Sobre o período de teste.** A conta nova entra num teste com limites
> maiores por algumas semanas e depois cai sozinha para o plano gratuito.
> Isso não afeta o painel do aquário: os 14 dias de retenção do plano
> gratuito valem para dados guardados **dentro** do Grafana, e o seu
> histórico está no Supabase. O Grafana só consulta na hora de desenhar.
> Quando o aviso de fim do teste aparecer, ignore — não clique em
> "Upgrade to Pro".

## Pegar os dados de conexão no Supabase

Abra o painel do seu projeto no Supabase e clique em **Connect**, no topo
da página. A janela mostra várias formas de conectar. Você precisa da
**Session pooler**, não da Direct connection.

> **Por que a Session pooler e não a direta.** No plano gratuito do
> Supabase a conexão direta só atende por **IPv6**. Os servidores do
> Grafana Cloud saem por IPv4, então a conexão direta simplesmente não
> fecha — dá tempo esgotado, sem mensagem de erro clara. A Session pooler
> atende por IPv4 e resolve. Se você errar essa escolha, vai passar meia
> hora achando que digitou a senha errada.

Anote os cinco campos:

| Campo | Onde está | Formato |
|---|---|---|
| Host | na Session pooler | `aws-N-REGIAO.pooler.supabase.com` |
| Port | na Session pooler | `5432` |
| Database | na Session pooler | `postgres` |
| User | na Session pooler | `postgres.SEUPROJETO` |
| Password | a senha que você definiu ao criar o projeto | — |

O usuário da pooler **não** é só `postgres`: ele leva o identificador do
projeto depois do ponto. Copie exatamente como aparece.

Se você não lembra a senha do banco, não tente adivinhar: em **Project
Settings → Database** existe a opção de gerar uma nova. Trocar a senha não
afeta o ESP32, que usa a chave `anon` pela API REST e não o Postgres
direto.

## Adicionar a fonte de dados no Grafana

No menu lateral: **Connections → Add new connection → PostgreSQL**, e
depois o botão **Add new data source**.

Preencha:

| Campo | Valor |
|---|---|
| Name | `Supabase ATO` |
| Host URL | o host da pooler, **com a porta**: `aws-N-REGIAO.pooler.supabase.com:5432` |
| Database name | `postgres` |
| Username | `postgres.SEUPROJETO` |
| Password | a senha do banco |
| TLS/SSL Mode | `require` |
| PostgreSQL Version | a mais alta da lista |
| Min time interval | `1m` |

O campo Host URL do Grafana aceita o host e a porta juntos, separados por
dois-pontos. Não deixe a porta de fora — sem ela o Grafana tenta a 5432 por
padrão, o que até funciona aqui, mas é melhor ser explícito.

Clique em **Save & test**. Tem de aparecer **Database Connection OK** em
verde. Se der erro, veja a tabela de diagnóstico no fim do capítulo.

## Importar o painel pronto

O arquivo `dashboard-ato.json` vem com o projeto, já montado. No menu:
**Dashboards → New → Import**, cole o conteúdo do arquivo ou envie o
arquivo, clique em **Load**, escolha a fonte de dados `Supabase ATO` na
caixa que aparece e confirme em **Import**.

O painel se chama **Aquário — ATO** e tem onze quadros:

| Quadro | Tipo | O que mostra |
|---|---|---|
| Nível do sump | número | última leitura, em % |
| Temperatura | número | última leitura, em °C |
| pH | número | última leitura |
| Vazão do retorno | número | última leitura, em L/h |
| Vazão do retorno — o rotor está sujando? | curva | a queda lenta que denuncia rotor sujo |
| Memória livre do ESP32 | curva | se cair sempre, há vazamento de memória |
| Temperatura da água | curva | média, mínima e máxima por intervalo |
| Nível do sump | curva | com as faixas de liga e desliga |
| pH | curva | com os limites de alarme |
| Ciclos de reposição por dia | curva | quantas vezes a bomba ligou |
| Alarmes | tabela | quando, qual e por quanto tempo |

A janela inicial é de 90 dias e a atualização automática é de 5 minutos.
Ambas se mudam no canto superior direito.

## Entender as consultas

Cada quadro é uma consulta SQL que você pode abrir e editar: passe o mouse
no título do quadro, **Edit**, e a consulta aparece embaixo.

Duas macros do Grafana aparecem em quase todas:

- `$__timeFilter(ts)` vira um `WHERE ts BETWEEN ... AND ...` com o período
  escolhido na tela. É o que faz o quadro responder ao seletor de tempo.
- `$__timeGroupAlias(ts, $__interval)` agrupa as linhas em baldes do
  tamanho certo para a largura do gráfico, e já nomeia a coluna como
  `time`, que é o que o Grafana espera.

Exemplo, a vazão em litros por hora — o ESP32 grava em centilitros por
minuto, e a conversão é na consulta, não no firmware:

```sql
SELECT
  $__timeGroupAlias(ts, $__interval),
  avg(vazao_clmin) * 0.6 AS "L/h"
FROM aquario
WHERE $__timeFilter(ts) AND vazao_clmin IS NOT NULL
GROUP BY 1
ORDER BY 1
```

O `IS NOT NULL` importa. Quando um sensor falha, o ESP32 grava `null`
naquele campo em vez de zero — justamente para que a média não seja
puxada para baixo por leituras que nunca existiram. Toda consulta de
média tem de filtrar os nulos.

## Alertas: deixe no Telegram

O Grafana tem alertas próprios, mas **não use para o aquário**. Dois
motivos.

O alerta do Grafana só dispara quando ele consulta o banco, e ele consulta
de poucos em poucos minutos. Entre o problema acontecer e o aviso chegar
podem passar dez minutos ou mais — tempo demais para nível alto no sump.

Pior: se o ESP32 parar de enviar, o Grafana não vê alarme nenhum. Ele vê
ausência de dados, que é diferente, e na configuração padrão fica calado.
Ou seja, justo a falha mais grave é a que ele não avisa.

O Telegram avisa direto do ESP32, no instante em que o alarme sobe, sem
depender de banco nem de nuvem intermediária. Use o Grafana para
**tendência** — a vazão caindo ao longo de semanas, o pH derivando, o
consumo de água subindo — e o Telegram para **urgência**.

## Guardar uma cópia do painel

O `dashboard-ato.json` é o seu backup. Se um dia a conta do Grafana sumir,
você cria outra, aponta para o mesmo Supabase e importa o arquivo: dois
minutos, e nenhum dado se perde, porque os dados nunca estiveram no
Grafana.

Se você mexer no painel e quiser guardar a versão nova: **Dashboard
settings → JSON Model**, copie o conteúdo e salve por cima do arquivo.

## Quando não funciona

| Sintoma | Causa provável | O que fazer |
|---|---|---|
| Save & test fica girando e dá tempo esgotado | está usando a Direct connection, que é IPv6 | troque para o host da Session pooler |
| `password authentication failed` | o usuário está só como `postgres` | use `postgres.SEUPROJETO`, com o identificador |
| `SSL is not enabled on the server` | TLS/SSL Mode em `disable` | mude para `require` |
| Conecta, mas os quadros ficam vazios | não há linha no período escolhido | abra a janela para 90 dias; confira no Supabase se a tabela tem dados |
| `relation "aquario" does not exist` | o SQL de criação não rodou, ou rodou em outro projeto | rode o `01-tabela.sql` no projeto certo |
| Os números aparecem mas as curvas não | a coluna de tempo não se chama `time` | use `$__timeGroupAlias`, que já renomeia |
| Tudo vazio depois de meses funcionando | o ESP32 parou de enviar | veja o `LOG_DESTINO` no firmware e a página web do ATO |
