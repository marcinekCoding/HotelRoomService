# Hotel: wielowątkowy serwer TCP w C

Serwer rezerwacji pokoi napisany w C na gniazdach POSIX, bez zewnętrznych bibliotek. Klient łączy się przez sieć, wybiera rozmiar pokoju i dostaje numer wolnego pokoju. Wielu klientów może rezerwować jednocześnie, a żaden pokój nie trafi do dwóch osób.

Powstał na moim własnym serwerze: starym komputerze, na którym zainstalowałem Debiana.

## Jak to działa

```
klient ──TCP──> accept() ──> osobny wątek ──> szukanie pokoju ──> odpowiedź
                                                   │
                                          mutex na każdy pokój
```

- Każdy klient ma własny wątek, więc jeden wolny klient nie blokuje pozostałych.
- Każdy pokój ma własny mutex, więc różne pokoje można rezerwować równocześnie.
- Gdy brakuje pokoju w wybranym rozmiarze, klient dostaje większy.
- Ctrl+C zamyka serwer: czekający klienci dostają wiadomość, a zasoby są zwalniane.
- Rezerwacje są zapisywane do pliku `recepdata.txt` i wracają po restarcie serwera.

## Uruchomienie

```
make
./server
```

`make asan` i `make tsan` budują wersje, które wykrywają błędy pamięci i wyścigi między wątkami.

Kod jest podzielony na `server.c` (sieć, wątki, sygnały), `room.c` (pokoje) i `storage.c` (zapis i odczyt pliku).

W drugim terminalu:

```
nc 127.0.0.1 8080
```

Serwer wita gościa i wypisuje dostępne rozmiary. Wpisz numer i Enter: `0` zwykły, `1` rodzinny, `2` apartament, `3` prezydencki.

```
Welcome to our hotel! Please choose a room size:
0 - regular
1 - family
2 - apartment
3 - presidential
Your choice: 2
Here is the key to room: 3 of size apartment
```

## Plik z rezerwacjami

Pierwsza linia to liczba pokoi, a każda następna to jeden pokój: numer, zajęty (`0` lub `1`), rozmiar.

```
3
0 0 2
1 1 0
2 0 3
```

Gdy pliku nie ma, serwer losuje 5 pokoi. Plik powstaje w katalogu, z którego uruchomiono serwer. Żeby zwolnić wszystkie pokoje, zatrzymaj serwer i usuń plik.

## Problemy, które rozwiązałem

**Dwie osoby w jednym pokoju.** Sprawdzenie, czy pokój jest wolny, i jego zajęcie odbywają się pod jednym mutexem. Rozdzielone pozwoliłyby dwóm wątkom zająć ten sam pokój.

**Wątki nadpisujące sobie dane.** Argumenty wątku na stosie pętli byłyby nadpisywane przez kolejnego klienta. Każdy klient ma więc własną strukturę na stercie, którą zwalnia jego wątek.

**Wolny klient blokujący pokój.** Odpowiedź jest wysyłana dopiero po zwolnieniu mutexa.

**Zamykanie w trakcie rezerwacji.** Osobny wątek odbiera SIGINT przez `sigwait` i ustawia flagę `stop`. Główna pętla używa `poll` z limitem czasu, więc nie utknie w `accept`. Pamięć pokoi jest zwalniana dopiero, gdy licznik aktywnych klientów spadnie do zera.

**Rezerwacja znikająca po awarii.** Plik jest zapisywany po każdej rezerwacji, zanim klient dostanie klucz. Dane trafiają najpierw do pliku tymczasowego, który przez `rename` zastępuje stary, więc przerwany zapis nie niszczy poprzednich danych.

**Zakleszczenie przy zapisie.** Zapis blokuje mutexy wszystkich pokoi, zawsze w tej samej kolejności. Wątek zwalnia wcześniej mutex swojego pokoju, bo inaczej czekałby sam na siebie.

**Serwer, który nie wstawał bez klawiatury.** Po odłączeniu monitora i klawiatury serwer znikał z sieci. Przyczyną nie była sieć: BIOS zatrzymywał start i czekał na klawisz F1.

## Serwer

- Debian 13 na Intel Core i7-2600K, 16 GB RAM
- zdalne zarządzanie przez SSH z kluczem Ed25519

## Ograniczenia

- Zajętego pokoju nie da się zwolnić przez serwer.
- Połączenie nie jest szyfrowane, więc serwer działa tylko w sieci lokalnej.

## Plany

- [x] praca bez limitu klientów
- [x] uruchamianie jako usługa systemd
- [x] zapis rezerwacji do pliku
- [ ] wymeldowanie, czyli zwalnianie pokoju
- [ ] obsługa HTTP, czyli rezerwacja z przeglądarki
