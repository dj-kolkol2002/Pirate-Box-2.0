# Zakres publicznego pakietu

Źródła, zasoby, konfiguracja kafelków, cztery profile testów UI, audyt tłumaczeń i dokumentacja.
Nie zawiera backupów, binarek, buildów, logów, profili, danych kont, prywatnej
konfiguracji ani lokalnych narzędzi wdrożeniowych i historycznego baseline’u.

W kopii eksportowej usunięto nazwę lokalnego użytkownika i zmieniono przykłady
prywatnych adresów na adresy dokumentacyjne 192.0.2.0/24. Profil Chromium
korzysta z ~. Robocza instalacja nie została zmieniona.

Testy publiczne: cztery profile UI oraz audyt tłumaczeń. Lokalna kontrola chronionych historycznych
plików nie jest eksportowana ani zastępowana nowym, pozornym baseline’em.
Wycofany ekran audio pozostaje tylko dla istniejących testów jego usterek.

To nadal nie jest instalator wszystkich backendów/usług całego urządzenia.
Przed publikacją autor powinien wybrać właściwą licencję i dodać LICENSE:
ten eksport nie nadaje automatycznie nowej licencji projektowi.

Sprawdzenie plików po rozpakowaniu: sha256sum -c SHA256SUMS.
