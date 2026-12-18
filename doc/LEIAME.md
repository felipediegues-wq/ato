# Documentação do ATO

```
doc/
  montar.sh     monta tudo do zero: figuras, tabelas e PDF
  cap/*.md      os 12 capítulos, em markdown
  gen/*.py      os geradores de figura e de tabela
  img/*.png     as figuras (geradas; não edite à mão)
  out/          o HTML e o PDF prontos
  ATO-manual-geral.pdf   a última versão publicada
```

## Por que montar em vez de editar o PDF

Tudo que tem número de GPIO, número de linha do firmware ou contagem de
relés é **lido de `firmware/src/main.cpp`**, nunca digitado no texto:

| O que | Quem lê o firmware |
|---|---|
| Pinagem, diagrama geral, boias, fluxímetro | `gen/figuras.py`, `gen/boias.py`, `gen/geral.py`, `gen/fluximetro_caderno.py` |
| Linhas das chaves de compilação | `gen/sincroniza_chaves.py` |
| Mapa do código do capítulo SOFTWARE | `gen/mapa_codigo.py` |

Assim o desenho não tem como divergir do firmware. Trocou um pino, mudou
o número de relés, ligou `VENTILADOR 0`? Rode `./doc/montar.sh` e o manual
acompanha. O contrário — corrigir o texto à mão — foi o que deixou o
manual mostrando a boia no sump por três revisões.

## Precisa ter

Python com `matplotlib`, `markdown` e `pymupdf`, e o `google-chrome`
(é ele que gera o PDF, para que as fontes e a paginação saiam iguais às
da tela).
