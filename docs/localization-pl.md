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
- 226 wpisów DTC w 14 dodatkowych tabelach (w tym komplet CID_25, RAD12
  i RDCUDS), plus dokładne tłumaczenia wspólnych komunikatów.
  **Nie jest to kompletne tłumaczenie katalogu 108 975 opisów DTC.**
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

## Testy i kompilacja

```sh
python tools/run_host_tests.py
python tools/build.py
```

Wymagany SDK CFW 0.12.0 lub nowszy zgodnie z instrukcją projektu.
Testy hosta nie zastępują testów na CIC ani kompilacji SH4. W szczególności
należy sprawdzić wyświetlanie polskich znaków na rzeczywistym HMI, wybór
języka, długie opisy i zachowanie ekranów diagnostyki w zaparkowanym aucie.
