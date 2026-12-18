# Currency Converter

A C program that converts an amount from one currency to another, packaged in Docker and used by a small website.

## How it works

The C program reads one line from the keyboard: `<amount> <from> <to>`, for example `100 EUR USD`.

Every currency has a rate saying how much of it equals 1 EUR. To convert, the program changes the amount into EUR first, then into the target currency:

```
result = amount / rate_of_from_currency * rate_of_to_currency
```

Supported currencies: EUR, USD, GBP, JPY, CHF, CAD, AUD, INR.
The rates are fixed example values (not live) and can be edited at the top of `converter.c`.

## Files

| File | Purpose |
|------|---------|
| `converter.c` | The C program (the calculation) |
| `server.py` | Web server: serves the page and calls the compiled C program |
| `index.html` | The website |
| `Dockerfile` | Compiles the C file and packages the server |
| `Job.yaml` / `CronJob.yaml` | Kubernetes Job and daily CronJob running the converter |
| `test_converter.c` | All the tests in one C file, grouped by test type |
| `test.sh` | Builds and runs `test_converter.c` |
| `test-web.sh` | Quick shell checks of the running website |
| `.github/workflows/ci.yml` | CI: compile, test, build image |
| `.github/workflows/ci-website.yml` | CI: start the container and test the website |

## Run the C program directly

```
gcc -o converter converter.c
./converter
100 EUR USD
```

or in one line: `echo "100 EUR USD" | ./converter`

## Run the website with Docker

```
docker build -t currency-converter .
docker run -p 8000:8000 currency-converter
```

Open http://localhost:8000.

## Tests

All the tests are in one C file, `test_converter.c`. Every test uses the same example (100 EUR -> USD = 110.00).

```
./test.sh                # builds and runs all the tests
./test-web.sh            # quick extra checks of the website (container must be running)
```

The Docker (integration), website (system, API) and manual (end-to-end) tests are skipped, not failed, when Docker or the website is not available. To run them: `docker build -t currency-converter .`, then in another terminal `gcc -o converter converter.c` and `python3 server.py` (the server needs the compiled `converter` next to it; inside Docker this is done for you).

| Question | Test type | What it checks |
|----------|-----------|----------------|
| How much is tested at once? | Unit | `find_currency()` and `convert()` on their own |
| | Integration | The Docker image prints the same as the program |
| | System | The whole website meets the written requirements (R1, R2) |
| | End-to-end | A person converts 100 EUR in a real browser (manual) |
| When do I run it? | Smoke | It compiles without warnings and starts |
| | Sanity | One change worked: the rate is applied the right way round |
| | Regression | A table of earlier results still comes out the same |
| What is checked? | Acceptance | The user stories: get an answer, get told what to fix |
| | UI | The error shows the right format; the page has all its controls |
| | API | The JSON contract of `/api/convert` |
| | Validation | The input rules: what is accepted and what is refused |
| How well does it work? | Security | Hidden commands and very long input are refused; Docker is not root |
| | Performance | 20 runs take less than 5 seconds |

## Kubernetes

```
kubectl apply -f Job.yaml
kubectl apply -f CronJob.yaml
```
