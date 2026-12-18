# Confere a sintaxe do firmware em todas as combinacoes de compilacao.
# Nao emula o ESP32: pega erro que so apareceria depois de minutos de build.
set -e
falhou=0

compila() {   # $1 = rotulo, $2 = arquivo ja com os #define trocados
  sed 's#"../src/main.cpp"#"'"$2"'"#' main_test.cpp > /tmp/ct.cpp
  printf '%-34s ' "$1"
  if g++ -std=gnu++17 -fsyntax-only -Wall -Wformat=2 -Wno-unused-parameter \
       -Iinc -I. /tmp/ct.cpp 2>/tmp/err.txt; then echo "OK"
  else echo "FALHOU"; head -14 /tmp/err.txt; falhou=1; fi
}

# ---- TG_ATIVO x LOG_DESTINO, com o ventilador ligado ----
for tg in 0 1; do for dest in 0 1 2; do
  sed "s/#define TG_ATIVO      0 /#define TG_ATIVO      $tg /;
       s/#define LOG_DESTINO   0\$/#define LOG_DESTINO   $dest/;
       s|\"COLE_AQUI_O_TOKEN_DO_BOTFATHER\"|\"123:abc\"|;
       s|\"COLE_AQUI_O_SEU_CHAT_ID\"|\"5551234\"|" ../src/main.cpp > /tmp/c.cpp
  compila "TG=$tg DESTINO=$dest VENT=1" /tmp/c.cpp
done; done

# ---- sem ventilador: quem montou so a resistencia ----
sed 's/#define VENTILADOR 1/#define VENTILADOR 0/' ../src/main.cpp > /tmp/cv0.cpp
compila "VENT=0" /tmp/cv0.cpp

# ---- chave de dois contatos: so convive com VENTILADOR 0 ----
sed 's/#define VENTILADOR 1/#define VENTILADOR 0/;
     s/#define CHAVE_DOIS_CONTATOS  0/#define CHAVE_DOIS_CONTATOS  1/' \
    ../src/main.cpp > /tmp/c2.cpp
compila "CHAVE_2_CONTATOS VENT=0" /tmp/c2.cpp

# ---- e o #error tem de disparar quando os dois disputam o GPIO 23 ----
sed 's/#define CHAVE_DOIS_CONTATOS  0/#define CHAVE_DOIS_CONTATOS  1/' \
    ../src/main.cpp > /tmp/c3.cpp
sed 's#"../src/main.cpp"#"/tmp/c3.cpp"#' main_test.cpp > /tmp/c3t.cpp
printf '%-34s ' "CHAVE_2 + VENT=1 (deve recusar)"
if g++ -std=gnu++17 -fsyntax-only -Iinc -I. /tmp/c3t.cpp 2>/tmp/e3.txt; then
  echo "FALHOU - compilou e nao devia"; falhou=1
else
  grep -q "GPIO 23 nao cabe" /tmp/e3.txt && echo "OK (recusou)" \
    || { echo "FALHOU - recusou por outro motivo"; head -5 /tmp/e3.txt; falhou=1; }
fi

exit $falhou
