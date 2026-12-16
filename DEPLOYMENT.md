# Aktualizacja własnej instalacji

Publiczny pakiet zawiera źródła, nie lokalne kopie produkcji, stabilny Recovery
ani instalator przypięty do konkretnego hosta.

1. Zachowaj sprawdzoną kopię obecnych binarek, aktywnego apps.json i konfiguracji.
2. Zbuduj i przetestuj nową wersję poza produkcją, z maksymalnie dwoma zadaniami.
3. Zapewnij niezależny dostęp administracyjny. Nie zatrzymuj usługi z terminala
   należącego do jej grupy procesów; może to przerwać samo wdrożenie.
4. Zaplanuj wymianę właściwych plików i ewentualny restart. Pełne cmake --install
   może nadpisać apps.json; najpierw sprawdź listę instalowanych plików.
5. Nie nadpisuj stabilnego Recovery ani konfiguracji backendów.
6. Zweryfikuj uruchomioną binarkę, dostęp do interfejsu i stan usługi.
7. Jeśli wersja nie działa, przywróć wcześniej zweryfikowane pliki własną,
   przetestowaną procedurą. Nie traktuj kopii lokalnej jako backupu całego systemu.

Instalacja od zera: [docs/INSTALLATION.md](docs/INSTALLATION.md).
Zależności pełnego urządzenia: [docs/INTEGRATIONS.md](docs/INTEGRATIONS.md).
