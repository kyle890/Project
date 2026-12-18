#!/usr/bin/env bash
# Tests for the running website, grouped by test type.
# Usage: BASE_URL=http://localhost:8000 ./test-web.sh [smoke|integration|sanity|regression|e2e|all]
set -u
BASE_URL=${BASE_URL:-http://localhost:8000}
fail=0

pass() { echo "PASS: $1"; }
bad()  { echo "FAIL: $1"; fail=1; }

body()   { curl -s "$BASE_URL$1"; }
status() { curl -s -o /dev/null -w '%{http_code}' "$BASE_URL$1"; }

# SMOKE: is the website up at all?
smoke() {
  echo "== SMOKE TESTS =="
  body /health | grep -q '"status": "ok"' && pass "health endpoint answers" || bad "health endpoint answers"
  [ "$(status /)" = "200" ] && pass "home page loads" || bad "home page loads"
}

# INTEGRATION: web server + C program working together
integration() {
  echo "== INTEGRATION TESTS =="
  resp=$(body "/api/convert?amount=100&from=EUR&to=USD")
  echo "$resp" | grep -q '"result": 110.0' && pass "server gets the right result from the C program" || bad "server + C program (got: $resp)"
  resp=$(body "/api/convert?amount=10&from=EUR&to=XYZ")
  echo "$resp" | grep -q "unknown currency" && pass "C program error message reaches the user" || bad "error message (got: $resp)"
}

# SANITY: do the answers make sense?
sanity() {
  echo "== SANITY TESTS =="
  body "/api/convert?amount=50&from=GBP&to=GBP" | grep -q '"result": 50.0' && pass "same currency keeps the amount" || bad "same currency keeps the amount"
  body "/api/convert?amount=0&from=EUR&to=JPY" | grep -q '"result": 0.0' && pass "zero converts to zero" || bad "zero converts to zero"
}

# REGRESSION: things that must keep working / stay rejected
regression() {
  echo "== REGRESSION TESTS =="
  body "/api/convert?amount=100&from=eur&to=gbp" | grep -q '"result": 85.0' && pass "lowercase currency codes are accepted" || bad "lowercase codes"
  [ "$(status "/api/convert?amount=abc&from=EUR&to=USD")" = "400" ] && pass "text amount returns 400" || bad "text amount returns 400"
  [ "$(status "/api/convert?amount=nan&from=EUR&to=USD")" = "400" ] && pass "nan amount returns 400" || bad "nan amount returns 400"
  [ "$(status "/api/convert?amount=-5&from=EUR&to=USD")" = "400" ] && pass "negative amount returns 400" || bad "negative amount returns 400"
  [ "$(status "/api/convert?amount=10&from=EUR&to=XYZ")" = "400" ] && pass "unknown currency returns 400" || bad "unknown currency returns 400"
  [ "$(status /does-not-exist)" = "404" ] && pass "unknown page returns 404" || bad "unknown page returns 404"
}

# END-TO-END: the whole user journey, like a real user would do it.
# (curl is not a real browser, so we follow the steps the page itself takes.)
e2e() {
  echo "== END-TO-END TESTS =="
  page=$(body /)
  echo "$page" | grep -q 'id="convert"' && pass "step 1: user opens the page and sees the Convert button" || bad "step 1: page has Convert button"
  echo "$page" | grep -q '/api/convert' && pass "step 2: the button is wired to the conversion API" || bad "step 2: button wired to API"
  resp=$(body "/api/convert?amount=100&from=EUR&to=USD")
  echo "$resp" | grep -q '"result": 110.0' && pass "step 3: clicking Convert (100 EUR -> USD) gives 110.00 USD" || bad "step 3: conversion (got: $resp)"
}

case "${1:-all}" in
  smoke)       smoke ;;
  integration) integration ;;
  sanity)      sanity ;;
  regression)  regression ;;
  e2e)         e2e ;;
  all)         smoke; integration; sanity; regression; e2e ;;
  *) echo "Usage: $0 [smoke|integration|sanity|regression|e2e|all]"; exit 2 ;;
esac

exit $fail
