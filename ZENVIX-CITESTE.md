# Zenvix Client (fork MTA:SA)

Acesta e codul sursa al MTA:SA (https://github.com/multitheftauto/mtasa-blue),
cu urmatoarele modificari pentru Zenvix RPG:

- Numele ferestrei si al mesajelor: "MTA: San Andreas" -> "Zenvix RPG" (in tot folderul Client)
- Logo-ul din meniul principal: Shared/data/MTA San Andreas/MTA/cgui/images/background_logo.png
- Shared/sdk/version.h: MTA_DM_FULL_STRING = "Zenvix Client", tip build UNSTABLE
  (cum recomanda echipa MTA pentru fork-uri)

## Licenta (obligatoriu)

MTA este sub licenta GNU GPL v3. Daca distribui clientul Zenvix jucatorilor trebuie:
- sa publici codul sursa modificat (de exemplu un repository public pe GitHub)
- sa pastrezi notele de copyright si fisierul LICENSE
- sa spui ce ai modificat (lista de mai sus)

## Cum il compilezi pe Windows

1. Instaleaza:
   - Visual Studio 2026 Community (gratuit), cu "Desktop development with C++"
   - Microsoft DirectX SDK (June 2010)
   - Git for Windows (optional)
2. Dezarhiveaza proiectul intr-o cale scurta, fara spatii: C:\zenvix-client
3. Dublu-click pe win-create-projects.bat
4. Deschide Build\MTASA.sln in Visual Studio, alege Release si apasa Build > Build Solution
   (sau ruleaza win-build.bat). Prima compilare dureaza mult.
5. Dublu-click pe win-install-data.bat (descarca fisierele necesare, inclusiv netc.dll)
6. Porneste clientul din folderul Bin: "Multi Theft Auto.exe"

## Anticheat

Build-urile de fork primesc un anticheat slab. Inainte sa-l dai jucatorilor,
inlocuieste netc.dll cu versiunea "forks full AC" descrisa aici:
https://wiki.multitheftauto.com/wiki/Forks_Full_AC
si tine codul la zi cu mtasa-blue (altfel netc nu mai e compatibil).

## Atentie

- Codul e versiunea in dezvoltare (1.7). Daca clientul nu se conecteaza la serverul 1.6,
  foloseste si serverul compilat din acelasi cod (Bin\server).
- Inca foloseste aceleasi chei de registry si foldere ca MTA oficial,
  deci nu-l instala peste MTA-ul oficial; tine-l in folderul lui.
