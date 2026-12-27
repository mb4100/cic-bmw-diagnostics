# Polish localization / Polska wersja

CIC reports its current language to the app through CFW's language callback.
The Polish language identifier is 18, Spanish is 4; all other identifiers
continue to use English. No separate setting or change to vehicle coding is
required. Language changes are applied to the open screen without vehicle
queries, including previously received diagnostic data.

## Zakres

- Polski interfejs wszystkich ekranów i komunikatów aplikacji; angielski i
  hiszpański pozostają dostępne. Kody DTC, identyfikatory ECU, wartości,
  jednostki, protokoły i format raportów nie zmieniają się.
- Polskie kategorie wszystkich sterowników z katalogu oraz dokładniejsze nazwy
  wybranych wariantów F25. Identyfikator SGBD pozostaje widoczny.
- Polskie etykiety podstawowych danych rozszerzonych oraz wybranych parametrów.
  Nieprzetłumaczone etykiety oznaczone są jako oryginalne.
- Pierwszy etap: 226 wpisów DTC w 14 dodatkowych tabelach (w tym komplet CID_25, RAD12
  i RDCUDS), plus dokładne tłumaczenia wspólnych komunikatów.
  Pierwszy etap nie był kompletnym tłumaczeniem katalogu 108 975 opisów DTC.
  Aktualny stan potwierdza polecenie `python tools/translate_catalog_pl.py --check`.
  Opisy z brakującym tłumaczeniem nadal są dostępne w oryginalnym brzmieniu
  (wiele jest po niemiecku), z etykietą „Opis oryginalny:”.
  Brak tłumaczenia nie wpływa na odczyt, rozpoznanie ani kasowanie błędu.

## Rozszerzanie tłumaczeń

Każdy plik `catalog/pl/dtc/<SGBD>.txt` zawiera wpisy
`KOD6HEX<TAB>opis po polsku`, UTF-8 bez BOM. Należy zachować klucz z
oryginalnego pliku `catalog/dtc/<SGBD>.txt`, bez zmiany kodów i znaczenia
diagnostycznego. Brak pliku lub klucza oznacza powrót do oryginału, nie
ogólny lub wymyślony opis. Pakowanie przez istniejący `tools/build.py`
automatycznie nadaje nakładce nazwę `pl-dtc-<SGBD>.txt`.

Nazwy kategorii ECU, wspólne dokładne opisy i etykiety danych rozszerzonych
znajdują się w `src/catalog.c`. Pierwotne tabele i licencja są zachowane.
Zachowuj pliki `LICENSE.md` oraz `NOTICE.md` w dystrybucji.

## Pełne tłumaczenie wsadowe (wszystkie DTC)

Generator `tools/translate_catalog_pl.py` używa lokalnego modelu NLLB-200
(600M, CC BY-NC 4.0, model Meta z Hugging Face), automatycznego wykrywania
języka, deduplikacji oraz bazy SQLite do wznawiania. Oryginalny katalog
i wcześniejsze tłumaczenia ręczne pozostają niezmienione. Generowane opisy
są tłumaczeniami maszynowymi; nie stanowią jeszcze weryfikacji terminologii
przez specjalistę. Model nie jest dystrybuowany z aplikacją.

Uruchom w katalogu repozytorium (Python 3.11 lub 3.12):

```sh
python -m pip install torch --index-url https://download.pytorch.org/whl/cpu
python -m pip install -r tools/requirements-translation.txt
python tools/translate_catalog_pl.py
python tools/translate_catalog_pl.py --check
```

Skrypt pobiera model tylko na potrzeby obliczeń, nie korzysta z zewnętrznego API
tłumaczeń. Na CPU zadanie może trwać kilka godzin lub dłużej. Przerwanie i
ponowne uruchomienie w tym samym katalogu wznawia pracę z cache w `out/`.
Po zakończeniu `--check` wymaga 100% zgodności kluczy ze źródłem oraz danych
z `catalog/catalog.json` (566 tabel, 108 975 wpisów). Liczba wpisów
identycznych ze źródłem i opisów z podejrzanymi identyfikatorami jest osobno
raportowana do przeglądu w `out/*.review.tsv`; skróty techniczne mogą być
identyczne. Dłuższe opisy (do 1000 bajtów UTF-8) są stronicowane.

## Testy i kompilacja

```sh
python tools/run_host_tests.py
python tools/build.py
```

Wymagany SDK CFW 0.12.0 lub nowszy zgodnie z instrukcją projektu.
Testy hosta nie zastępują testów na CIC ani kompilacji SH4. W szczególności
należy sprawdzić wyświetlanie polskich znaków na rzeczywistym HMI, wybór
języka, długie opisy i zachowanie ekranów diagnostyki w zaparkowanym aucie.
