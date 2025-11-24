#!/bin/bash
PORT=12345
SERVER=./binary/list_server
CLIENT=./binary/list_client

# arranca servidor (num outro terminal já deve estar a correr)
# $SERVER $PORT &

# abre 5 clientes “pendurados”
for i in {1..5}; do
  echo "Abrindo cliente $i (mantém ligação)…"
  (tail -f /dev/null | $CLIENT 127.0.0.1:$PORT > client_$i.log 2>&1) &
done

sleep 1

# tenta o 6.º (deve receber BUSY)
echo "Testando cliente 6 (espera BUSY)…"
$CLIENT 127.0.0.1:$PORT <<EOF
size
quit
EOF
