# handyman

Projekt do nauki automatyzacji i analizy ruchu sieciowego w Pythonie, z użyciem `requests` i `mitmproxy`.

## Projekty

| Katalog                         | Opis                                                                  |
|---------------------------------|-----------------------------------------------------------------------|
| [`test_server/`](test_server/)  | CTF w Flasku: zadania do nauki mitmproxy, z flagami i śledzeniem postępu |
| [`proxy/`](proxy/)              | manual mitmproxy: podgląd, przechwytywanie i modyfikowanie ruchu do serwera testowego |

Każdy projekt ma własne środowisko wirtualne (`.venv`) i własny plik `requirements.txt`. Instrukcje uruchomienia znajdziesz w README każdego katalogu.

## Szybki start

### 1. Instalacja (jednorazowo)

```bash
git clone <adres-repozytorium> handyman
cd handyman

# Serwer z zadaniami
python3 -m venv test_server/.venv
test_server/.venv/bin/pip install -r test_server/requirements.txt

# mitmproxy (tylko na komputerze, z którego rozwiązujesz zadania)
python3 -m venv proxy/.venv
proxy/.venv/bin/pip install -r proxy/requirements.txt
```

Po każdym `git pull` uruchom polecenia `pip install` jeszcze raz, bo mogły dojść nowe zależności.

### 2a. Serwer lokalnie (na tym samym komputerze)

```bash
cd test_server
.venv/bin/flask --app app run --debug
```

Strona: http://127.0.0.1:5000. Z `--debug` serwer przeładowuje się po każdej zmianie w kodzie.

### 2b. Serwer na Raspberry Pi (dostęp z sieci LAN)

Na Pi, po instalacji z kroku 1:

```bash
cd handyman/test_server
.venv/bin/flask --app app run --host 0.0.0.0 --port 8000
```

Strona: `http://<IP-Pi>:8000` (adres sprawdzisz na Pi poleceniem `hostname -I`). Na Pi nie używaj `--debug`, bo pozwala on uruchomić kod Pythona ze strony błędu. Rozwiązywanie problemów z połączeniem: [`test_server/README.md`](test_server/README.md).

### 3. Proxy

W osobnym terminalu, na komputerze z przeglądarką:

```bash
cd proxy
.venv/bin/mitmproxy --listen-host 127.0.0.1 --listen-port 8080
```

W przeglądarce ustaw proxy HTTP `127.0.0.1`, port `8080`, i otwórz adres serwera z kroku 2a lub 2b. Tryb bez ustawiania proxy w przeglądarce (reverse) i obsługa mitmproxy: [`proxy/README.md`](proxy/README.md).

### Przydatne

- Zadania otwierają się po kolei. `LOCK_EXERCISES = False` w [`test_server/app.py`](test_server/app.py) odblokowuje wszystkie.
- Postęp zerujesz na stronie `/flags`.
