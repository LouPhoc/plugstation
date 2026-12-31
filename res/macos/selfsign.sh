#!/usr/bin/env bash
set -euo pipefail
umask 077

openssl req -new -newkey rsa:3072 -nodes -x509 -days 3650 -quiet \
  -config selfsign.cnf \
  -keyout selfsign.key \
  -out selfsign.crt

fingerprint=$(
  openssl x509 -noout -fingerprint -sha1 -in selfsign.crt |
    cut -d '=' -f2 |
    tr -d ':' |
    tr 'A-Z' 'a-z')

password=$(openssl rand -hex 24)

openssl pkcs12 -export \
  -inkey selfsign.key \
  -in selfsign.crt \
  -out selfsign.p12 \
  -passout "pass:$password" \
  -keypbe PBE-SHA1-3DES \
  -certpbe PBE-SHA1-3DES \
  -macalg sha1

p12=$(base64 < selfsign.p12 | tr -d '\n')

printf 'MACOS_SIGNING_SHA1=%s\n' "$fingerprint"
printf 'MACOS_SIGNING_P12_PASSWORD=%s\n' "$password"
printf 'MACOS_SIGNING_P12_BASE64=%s\n' "$p12"
