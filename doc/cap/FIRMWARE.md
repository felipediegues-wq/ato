# Configuração do firmware

O firmware tem dois tipos de ajuste, e a diferença importa.

**As chaves de compilação** ficam no alto do `main.cpp`, decidem o que
entra no binário, e mudá-las exige recompilar e regravar. São poucas.

**Os parâmetros de operação** ficam numa estrutura de configuração, são
gravados na memória não-volátil do ESP32 (NVS) e se ajustam pela página
web, sem recompilar nada. São a maioria.

## As chaves de compilação

| Linha | Chave | Valor atual | O que faz |
|---|---|---|---|
| 60 | `TG_ATIVO` | `0` | `1` liga o acesso remoto pelo Telegram |
| 67 | `TG_VERIFICAR_CERT` | `1` | **deixe em 1** |
| 84 | `LOG_DESTINO` | `0` | `1` = planilha do Google, `2` = Supabase |
| 153 | `CHAVE_DOIS_CONTATOS` | `0` | `1` = chave de dois contatos, no GPIO 23 |
| 169 | `VENTILADOR` | `1` | `0` remove o 4º relé e libera o GPIO 23 |
| 204 | `CFG_VERSAO` | `4` | versão do formato da configuração gravada |

`CHAVE_DOIS_CONTATOS` e `VENTILADOR` disputam o mesmo GPIO 23. Ligar os
dois não compila: o firmware tem um `#error` que diz isso com todas as
letras, de propósito — é melhor descobrir no compilador do que na bancada.

Além dessas, as polaridades do hardware, na seção 3:

```cpp
#define RELE_ATIVO_LOW      true   // maioria dos modulos chineses
#define BOIA_HH_ATIVA_LOW   true   // LOW = nivel alto-alto detectado
#define BOIA_LOW_ATIVA_LOW  true   // LOW = reservatorio vazio
```

Se o seu módulo de relé acionar invertido — liga quando deveria desligar —
é aqui que se corrige, não na fiação.

### `TG_VERIFICAR_CERT` fica em 1

Em `0`, o ESP32 aceita qualquer servidor que se apresente como Telegram,
sem conferir o certificado. Qualquer um no caminho da conexão consegue se
passar pelo Telegram e mandar comando para o seu aquário — inclusive
`/parar`. A chave existe só para diagnosticar falha de certificado, e volta
para `1` assim que o diagnóstico acabar.

### `CFG_VERSAO` e a calibração do pH

Este número é a razão pela qual você pode regravar o firmware sem perder a
calibração do pH.

A configuração vive na NVS, que sobrevive a regravação e a queda de energia.
No boot, o firmware compara o `CFG_VERSAO` do código com o que está gravado
na memória. Se **bater**, usa o que está lá — sua calibração, seus
setpoints, sua escala de nível. Se **não bater**, descarta tudo e volta aos
padrões do código.

A troca só é necessária quando o *significado* de um parâmetro muda — como
aconteceu ao trocar milímetros por porcentagem na escala de nível. Ler um
valor antigo com significado novo dá um sistema que parece funcionar e está
completamente errado, o que é pior do que não funcionar.

> **Ou seja:** enquanto `CFG_VERSAO` continuar em **4**, trocar de notebook,
> regravar, atualizar bibliotecas — nada disso mexe na sua calibração. Se
> você algum dia vir o pH voltar a 4,00/6,86 sozinho, foi esse número que
> mudou.

## Os parâmetros de operação

Todos ajustáveis pela página web. Os valores abaixo são os padrões do
código, que valem numa instalação nova.

### Escala do nível

O sensor entrega distância em milímetros. Duas medidas transformam isso em
porcentagem de sump cheio:

| Parâmetro | Padrão | O que é |
|---|---|---|
| `dist_100pc` | 200 mm | distância até a água com o sump **cheio** |
| `dist_0pc` | 600 mm | distância até a água com o sump **vazio** |

É o único ajuste de escala, e é obrigatório fazer na instalação — veja o
capítulo de manutenção. Perceba que a distância **diminui** quando o nível
sobe; o firmware inverte o sentido e entrega um número que cresce junto com
a água, que é muito mais fácil de ajustar.

### Reposição

| Parâmetro | Padrão | O que é |
|---|---|---|
| `liga_pct` | 40,0 % | abaixo disso a bomba **liga** |
| `desliga_pct` | 60,0 % | acima disso a bomba **desliga** |
| `hh_pct` | 90,0 % | acima disso dispara o alarme de nível alto |
| `timeout_s` | 180 s | tempo máximo de bomba ligada num ciclo |
| `dist_min_mm` | 200 mm | zona morta do AJ-SR04M |
| `dist_max_mm` | 6000 mm | alcance útil do sensor |

A faixa de 20 pontos entre liga e desliga é histerese: sem ela, a bomba
ligaria e desligaria dezenas de vezes por minuto no ponto de corte.

O `timeout_s` é o contra-golpe se tudo o mais falhar. Se a bomba ficou 180
segundos ligada sem o nível subir, há algo errado — mangueira solta,
reservatório vazio que a boia não pegou, sensor mentindo — e o firmware
desliga e alarma, em vez de continuar bombeando.

### Vazão da bomba de retorno

| Parâmetro | Padrão | O que é |
|---|---|---|
| `fluxo_ref_lh` | 900 L/h | vazão medida com o rotor **limpo** |
| `fluxo_alerta_pc` | 80 % | abaixo disso, aviso de limpeza |
| `fluxo_alarme_pc` | 60 % | abaixo disso, alarme |
| `fluxo_atraso_s` | 120 s | tempo abaixo do limite antes de acusar |

O atraso de dois minutos existe porque a vazão oscila: bolha na linha,
variação de tensão na rede, agitação da superfície. Sem o atraso, o sistema
alarmaria várias vezes por dia sem motivo.

### pH

| Parâmetro | Padrão | O que é |
|---|---|---|
| `ph_adc_baixo` | 2030 | leitura crua do ADC na solução de pH 4,00 |
| `ph_adc_alto` | 1500 | leitura crua na solução de pH 6,86 |
| `ph_ref_baixo` | 4,00 | pH da primeira solução tampão |
| `ph_ref_alto` | 6,86 | pH da segunda |
| `ph_min_x100` | 7,80 | alarme abaixo disso |
| `ph_max_x100` | 8,50 | alarme acima disso |
| `ph_ativo` | 1 | `0` desliga o monitoramento |

As soluções tampão são de pH 4,00 e 6,86 porque são as que se acham, e a
reta que passa por elas se estende até a faixa do marinho. Os limites de
alarme (7,80 a 8,50) são a faixa do aquário, não a da calibração.

### Temperatura

| Parâmetro | Padrão | O que é |
|---|---|---|
| `temp_ativo` | 1 | `0` desliga a resistência por completo |
| `sp_temp_x10` | 25,5 °C | setpoint |
| `sp_min_x10` | 22,0 °C | menor setpoint que a web aceita |
| `sp_max_x10` | 30,0 °C | maior setpoint que a web aceita |
| `temp_corte_x10` | 29,0 °C | **corte de segurança**: desliga e trava |
| `histerese_x10` | 0,5 °C | liga em SP−h, desliga em SP+h |
| `tempo_min_s` | 30 s | tempo mínimo em cada estado |
| `frio_min` | 30 min | tempo abaixo do setpoint até acusar falha |
| `nivel_seg_pct` | 5,0 % | abaixo do "liga", bloqueia a resistência |

Quatro proteções independentes na resistência, e cada uma cobre uma falha
diferente:

- O **corte em 29 °C** trava. Resistência que não desliga mata o aquário em
  poucas horas, e esse é o único alarme que não se rearma sozinho nem
  quando a água esfria — tem de esfriar 0,5 °C **e** alguém rearmar.
- O **tempo mínimo de 30 s** evita que o relé fique chaveando.
- O `frio_min` de 30 minutos acusa resistência queimada: se está ligada há
  meia hora e a água não subiu, ela não está esquentando.
- O `nivel_seg_pct` bloqueia a resistência se o nível estiver 5 pontos
  abaixo do ponto de liga — resistência fora d'água queima, e pode pegar
  fogo.

### Ventilador

Vale só com a chave de compilação `VENTILADOR` em `1`. O ventilador sopra
a superfície da água: o resfriamento é por evaporação, então ele repõe
menos água do que parece — a reposição automática cobre a diferença.

| Parâmetro | Padrão | O que é |
|---|---|---|
| `sp_vent_x10` | 27,0 °C | acima disso o ventilador **liga** |
| `vent_hist_x10` | 0,3 °C | liga em SP+h, desliga em SP−h |
| `vent_tmin_s` | 60 s | tempo mínimo em cada estado |
| `vent_quente_min` | 60 min | tempo ligado sem a água cair até acusar falha |

Repare que a histerese é **invertida** em relação à da resistência: aqui
calor é o que se combate, então o acionamento é acima do setpoint, não
abaixo.

Duas regras de convivência com a resistência:

- **O ventilador tem prioridade.** Se os dois forem pedidos na mesma
  passagem, o firmware desliga a resistência. Água quente demais mata mais
  rápido do que água fria demais.
- **Parada remota desliga os dois.** Um `/parar` pelo Telegram ou o botão
  de emergência da página web derruba o ventilador junto.

O alarme `ALT_SEM_RESFRIA` dispara se o ventilador passou `vent_quente_min`
ligado e a água continua **1,0 °C** acima do setpoint. A margem é de 1,0 °C
e não de 2,0 por um motivo prático: com setpoint em 27,0 °C, 2,0 °C acima
seriam 29,0 °C, que é exatamente o corte de segurança — o corte travaria
primeiro e o alarme de "não esfria" nunca apareceria. O teste unitário
pegou isso antes do campo.

### Histórico

| Parâmetro | Padrão | O que é |
|---|---|---|
| `log_min` | 5 min | intervalo entre uma amostra e a seguinte |

Cinco minutos dão 288 linhas por dia, pouco mais de 100 mil por ano. O
plano gratuito do Supabase aguenta isso por anos.

### Display

| Parâmetro | Padrão | O que é |
|---|---|---|
| `disp_modo` | 0 | `0` = roda as telas, `1` = fica numa só |
| `disp_tela` | 0 | qual tela, quando o modo é fixo (0 a 4) |
| `rodizio_s` | 6 s | segundos em cada tela, no rodízio |
| `disp_alarme` | 1 | `1` = alarme puxa a tela do problema |

## Onde a configuração mora

```
   codigo (main.cpp)          NVS do ESP32              pagina web
   --------------------       ----------------          ----------
   valores de fabrica  --->   o que esta valendo  <-->  ajustes
   CFG_VERSAO = 4             sobrevive a queda         gravam na NVS
                              de energia e a
                              regravacao
```

Três coisas decorrem disso:

1. Ajuste pela web **persiste**. Não precisa repetir depois de regravar.
2. O botão **"Restaurar padrões"** na aba Sistema apaga a NVS e volta a
   tudo o que está nas tabelas acima — inclusive a calibração do pH e a
   escala de nível. Use quando a configuração ficar inconsistente, e saiba
   que vai ter de recalibrar.
3. Mudar um padrão no código **não** muda o que está valendo, porque a NVS
   tem precedência. Para um padrão novo valer, ou você ajusta pela web, ou
   restaura os padrões.

## Conferir o que está compilado

Depois de gravar, a página web, aba **Sistema**, mostra o estado real: qual
modo da chave, se o Telegram está ligado, qual o destino do histórico,
quanto de memória livre, há quanto tempo o ESP32 está de pé.

![A aba Sistema](/home/claude/doc/img/aba_sistema.png)

O endereço `/api/status` devolve o mesmo em JSON, se você quiser ler de
fora:

```
http://ato-aquario.local/api/status
```
