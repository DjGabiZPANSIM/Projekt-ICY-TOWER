/* Spis bibliotek (include) z wytłumaczeniem */
/* sortowanie/usuwanie elementów, max(), remove_if() */
#include <algorithm>
/* toupper(), isspace() - przeróbka i sprawdzanie znaków */
#include <cctype>
/* pliki: ifstream/ofstream do stats.txt */
#include <fstream>
/* cout, cin, getline - wejście/wyjście w terminalu */
#include <iostream>
/* map<string, ...> - statystyki: nick -> wyniki */
#include <map>
/* losowanie platform: mt19937, random_device, uniform_int_distribution */
#include <random>
/* string - napisy, nick gracza, linie z getline */
#include <string>
/* move() - przerzucanie stringa w konstruktorze */
#include <utility>
/* vector - lista platform + bufor ekranu */
#include <vector>
/* Windowsowe funkcje do włączenia obsługi ANSI (tylko na Windows) */
#ifdef _WIN32
#include <windows.h>
#endif
using namespace std;
/* ANSI czyszczenie ekranu */
/* ANSI - sposób sterowania terminalem za pomocą sekwencji ESC.
Przykłady takich sekwencji:
- "wyczyść ekran"
- "przesuń kursor na górę"
Dzięki temu gra może się odświeżać w miejscu, zamiast drukować w dół.
Na Linux/Mac zwykle działa od razu.
Na Windows czasem trzeba to włączyć w ustawieniach konsoli. */
#ifdef _WIN32
static void wlaczANSI() {
/* "dostęp" do wyjścia konsoli (tam gdzie trafia cout) */
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return;
/* aktualne ustawienia konsoli zapisane w zmiennej mode */
    DWORD mode = 0;
/* odczytanie aktualnych ustawień konsoli do mode */
    if (!GetConsoleMode(hOut, &mode)) return;
/* dopisanie opcji: obsługa sekwencji ANSI (ESC) */
    mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
/* zapisanie zmienionych ustawień z powrotem do konsoli */
    SetConsoleMode(hOut, mode);
}
#else
/* Na innych systemach zwykle nie jest potrzebne. */
static void wlaczANSI() {}
#endif
/* Czyszczenie ekranu i kursor w lewy górny róg.
   Dzięki temu każda klatka gry rysuje się od nowa na tym samym obszarze. */
static void wyczyscEkran() {
    cout << "\033[2J\033[H";
    cout.flush();
}
/* Statystyki */
/* Dane statystyk jednego gracza:
   najlepszy = najlepszy wynik
   gier = ile razy grane */
struct Staty {
    int najlepszy = 0;
    int gier = 0;
};
/* Klasa do obsługi pliku stats.txt:
   - wczytanie statów do mapy
   - dopisanie wyniku po grze
   - zapis mapy do pliku
   - pokazanie tabelki w menu */
class MenedzerStatystyk {
    string nazwaPliku;
    map<string, Staty> mapa; /* nick -> statystyki */
public:
/* ustawienie nazwy pliku i od razu wczytanie statystyk */
    explicit MenedzerStatystyk(string plik) : nazwaPliku(std::move(plik)) {
        wczytaj();
    }
/* wczytanie z pliku w formacie: nick najlepszy gier */
    void wczytaj() {
        mapa.clear();
        ifstream in(nazwaPliku);
        if (!in) return; /* brak pliku = brak statystyk */
        string nick;
        int best = 0, gier = 0;
        while (in >> nick >> best >> gier) {
            mapa[nick] = Staty{best, gier};
        }}
/* zapis całej mapy do pliku od nowa */
    void zapisz() const {
        ofstream out(nazwaPliku, ios::trunc);
        for (const auto& [nick, st] : mapa) {
            out << nick << " " << st.najlepszy << " " << st.gier << endl;
        }}
/* dopisanie wyniku po grze:
       - +1 do liczby gier
       - jeśli wynik większy, to podmiana najlepszego */
    void dodajWynik(const string& nick, int wynik) {
        auto& st = mapa[nick]; /* jak nie było, to tworzy się nowy wpis */
        st.gier++;
        st.najlepszy = max(st.najlepszy, wynik);
        zapisz();
    }
/* pokazanie statystyk w menu */
    void pokaz() {
        wyczyscEkran();
        cout << "=== STATYSTYKI ===" << endl << endl;
        if (mapa.empty()) {
            cout << "Brak danych." << endl;
        } else {
            cout << "Gracz\tBest\tGier" << endl;
            cout << "----------------------" << endl;
            for (const auto& [nick, st] : mapa) {
                cout << nick << "\t" << st.najlepszy << "\t" << st.gier << endl;
            }}
        cout << endl << "Enter aby wrocic...";
        string tmp;
        getline(cin, tmp);
    }};
/* Gra */
class Gra {
public:
/* Wynik gry zwracany do maina:
       wynik = zdobyte punkty
       blad = czy był zły klawisz (wtedy program ma się zakończyć)
       komunikat = tekst błędu */
    struct WynikGry {
        int wynik = 0;
        bool blad = false;
        string komunikat;
    };
private:
 /* Rozmiar planszy (obszar rysowania) */
    static constexpr int SZER = 10;
    static constexpr int WYS  = 15;
/* Ustawienia "fizyki" turowej */
    static constexpr int SILA_SKOKU = 4;
    static constexpr int GRAWITACJA = 1;
/* Platforma:
       y = wysokość platformy w świecie
       x = start platformy (od lewej)
       dl = długość platformy
       znak = '_' albo '-' */
    struct Platforma {
        int y = 0;
        int x = 1;
        int dl = 2;
        char znak = '_';
    };
/* Gracz to gwiazdka:
       x = pozycja w poziomie (między ścianami)
       y = wysokość w świecie (0 to ziemia)
       vy = prędkość pionowa:
            - dodatnie: leci w górę
            - 0: stoi
            - ujemne: spada */
    struct Gracz {
        int x = SZER / 2;
        int y = 0;
        int vy = 0;
    };
    Gracz gracz{};
    vector<Platforma> platformy{};
/* kameraY = wysokość świata, która jest na dole ekranu
       (to daje efekt "kamera idzie do góry") */
    int kameraY = 0;
/* wynik = najwyższa osiągnięta wysokość */
    int wynik = 0;
 /* koniec = przegrana, wyjscie = przerwanie T */
    bool koniec = false;
    bool wyjscie = false;
/* generator do losowania platform */
    mt19937 rng{random_device{}()};
public:
 /* główna pętla gry */
    WynikGry uruchom() {
        init();
        while (!koniec && !wyjscie) {
            rysuj();
            const auto cmd = pobierzKomende();
            if (cmd.blad) {
                return WynikGry{wynik, true, cmd.komunikat};
            }
            wykonajTure(cmd.klawisz);
        }
        rysuj();
        if (koniec) {
            cout << endl << ">>> KONIEC GRY! <<<" << endl;
            cout << "Enter aby wrocic...";
            string tmp;
            getline(cin, tmp);
        }
        return WynikGry{wynik, false, ""};
    }
private:
/* ustawienie startowego stanu gry */
    void init() {
        gracz = Gracz{};
        platformy.clear();
        kameraY = 0;
        wynik = 0;
        koniec = false;
        wyjscie = false;
/* zapas platform ponad ekranem */
        generujPlatformyDo(kameraY + WYS + 25);
    }
/* generowanie platform do wysokości doY */
    void generujPlatformyDo(int doY) {
        int y = platformy.empty() ? 2 : platformy.back().y;
        uniform_int_distribution<int> odst(2, 4);
        uniform_int_distribution<int> dlDist(2, 4);
        uniform_int_distribution<int> znakDist(0, 1);
        while (y < doY) {
            y += odst(rng);
            Platforma p;
            p.y = y;
            p.dl = dlDist(rng);
/* zakres startu platformy tak, żeby nie weszła w ściany */
            int maxStart = (SZER - 2) - p.dl;
            if (maxStart < 1) maxStart = 1;
            uniform_int_distribution<int> xDist(1, maxStart);
            p.x = xDist(rng);
            p.znak = (znakDist(rng) == 0) ? '_' : '-';
            platformy.push_back(p);
        }}
/* przeliczenie y świata na y ekranu */
    int worldToScreenY(int yWorld) const {
        return (WYS - 1) - (yWorld - kameraY);
    }
/* komenda z klawiatury */
    struct Komenda {
        char klawisz = ' ';
        bool blad = false;
        string komunikat;
    };
/* pobranie komendy:
       - pierwszy znak nie będący spacją
       - dopuszczone: W A D T lub pusty Enter */
    Komenda pobierzKomende() {
        string linia;
        if (!getline(cin, linia)) {
            return Komenda{' ', true, "ERROR: Brak wejscia (stdin)."};
        }
        char c = ' ';
        for (char ch : linia) {
            if (!isspace(static_cast<unsigned char>(ch))) {
                c = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
                break;
            }}
        if (c == ' ') return Komenda{' ', false, ""};
        if (c == 'W' || c == 'A' || c == 'D' || c == 'T') {
            return Komenda{c, false, ""};
        }
        return Komenda{' ', true, "ERROR: Zly przycisk! Dozwolone: W A D T lub pusty Enter"};
    }
/* jedna tura gry */
    void wykonajTure(char komenda) {
        if (komenda == 'T') {
            wyjscie = true;
            return;
        }
/* ruch poziomy */
        if (komenda == 'A') gracz.x -= 1;
        if (komenda == 'D') gracz.x += 1;
        if (gracz.x < 1) gracz.x = 1;
        if (gracz.x > SZER - 2) gracz.x = SZER - 2;
/* skok tylko gdy stoi */
        if (komenda == 'W' && gracz.vy == 0) {
            gracz.vy = SILA_SKOKU;
        }
/* zapamiętanie poprzedniej pozycji do kolizji */
        const int oldY = gracz.y;
        const int oldHead = oldY + 1;
/* grawitacja i ruch pionowy */
        gracz.vy -= GRAWITACJA;
        gracz.y += gracz.vy;
        if (gracz.y < 0) {
            gracz.y = 0;
            gracz.vy = 0;
        }
        const int newHead = gracz.y + 1;
/* kolizje */
        for (const auto& p : platformy) {
            const bool xAlign = (gracz.x >= p.x && gracz.x < p.x + p.dl);
            if (!xAlign) continue;
/* uderzenie głową w platformę */
            if (gracz.vy > 0) {
                if (oldHead < p.y && newHead >= p.y) {
                    koniec = true;
                    return;
                }
            } else {
/* lądowanie na platformie */
                if (oldY >= p.y && gracz.y <= p.y) {
                    gracz.y = p.y;
                    gracz.vy = 0;
                }}}
/* spadnięcie poniżej widoku */
        if (gracz.y < kameraY) {
            koniec = true;
            return;
        }
/* naliczanie punktów */
        wynik = max(wynik, gracz.y);
/* kamera idzie tylko w górę */
        const int targetCam = gracz.y - 6;
        if (targetCam > kameraY) kameraY = targetCam;
/* dokładanie platform w górze */
        if (!platformy.empty() && platformy.back().y < kameraY + WYS + 10) {
            generujPlatformyDo(kameraY + WYS + 25);
        }
/* usuwanie platform z dołu */
        platformy.erase(
            remove_if(platformy.begin(), platformy.end(),
                      [&](const Platforma& p) { return p.y < kameraY - 5; }),
            platformy.end());
    }
/* rysowanie planszy */
    void rysuj() const {
        wyczyscEkran();
        cout << "Wynik: " << wynik << endl << endl;
        vector<string> ekran(WYS, string(SZER, ' '));
/* ściany */
        for (int r = 0; r < WYS; ++r) {
            ekran[r][0] = '|';
            ekran[r][SZER - 1] = '|';
        }
/* platformy */
        for (const auto& p : platformy) {
            const int sy = worldToScreenY(p.y);
            if (sy < 0 || sy >= WYS) continue;
            for (int k = 0; k < p.dl; ++k) {
                const int sx = p.x + k;
                if (sx > 0 && sx < SZER - 1) ekran[sy][sx] = p.znak;
            }}
/* gracz */
        const int py = worldToScreenY(gracz.y);
        const int px = gracz.x;
        if (py >= 0 && py < WYS && px > 0 && px < SZER - 1) {
            ekran[py][px] = '*';
        }
        for (const auto& linia : ekran) {
            cout << linia << endl;
        }
        if (!koniec && !wyjscie) {
            cout << endl << "Sterowanie: W/A/D + Enter, T = wyjscie" << endl;
            cout << "Ruch: " << flush;
        }}};
/* menu gry */
int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    wlaczANSI();
    MenedzerStatystyk staty("stats.txt");
    while (true) {
        wyczyscEkran();
        cout << "==== ICY TOWER ====" << endl;
        cout << "1. Nowa gra" << endl;
        cout << "2. Statystyki" << endl;
        cout << "3. Wyjscie" << endl;
        cout << "Wybor: " << flush;
        string wybor;
        if (!getline(cin, wybor)) {
            cout << endl << "ERROR: Brak wejscia." << endl;
            return 0;
        }
        if (wybor == "1") {
            cout << "Nick: " << flush;
            string nick;
            getline(cin, nick);
            if (nick.empty()) nick = "Gracz";
            Gra gra;
            const auto res = gra.uruchom();
            if (res.blad) {
                wyczyscEkran();
                cout << res.komunikat << endl;
                cout << "Program zakonczony." << endl;
                return 0;
            }
            staty.dodajWynik(nick, res.wynik);
            wyczyscEkran();
            cout << "Zapisano wynik dla: " << nick << " = " << res.wynik << endl;
            cout << "Enter aby wrocic...";
            string tmp;
            getline(cin, tmp);
        } else if (wybor == "2") {
            staty.pokaz();
        } else if (wybor == "3") {
            break;
        }}
    return 0;
}