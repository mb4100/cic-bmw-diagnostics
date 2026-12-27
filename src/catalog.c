#include "catalog.h"
#include <cicfw/app.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int field(char **p, char **out)
{
    char *s = *p, *t = strchr(s, '\t');
    if (!t) return -1;
    *t = 0; *out = s; *p = t + 1;
    return 0;
}

int bd_open(BdFile *f, const char *name)
{
    f->at = f->n = 0;
    f->offset = 0;
    if (strlen(name) >= sizeof f->name) return -1;
    strcpy(f->name, name);
    return cfw_file_size(CFW_ASSET, name) < 0 ? -1 : 0;
}

/* As fgets, without the line end. A line that does not fit comes in parts. */
int bd_line(BdFile *f, char *out, unsigned cap)
{
    unsigned n = 0;
    int some = 0;
    while (n + 1u < cap) {
        char c;
        if (f->at == f->n) {
            long got = cfw_file_read(CFW_ASSET, f->name, f->offset, f->buffer, sizeof f->buffer);
            if (got <= 0) break;
            f->n = (unsigned)got; f->at = 0; f->offset += (unsigned)got;
        }
        c = f->buffer[f->at++];
        some = 1;
        if (c == '\n') break;
        out[n++] = c;
    }
    while (n && out[n - 1] == '\r') n--;
    out[n] = 0;
    return some;
}

int bd_catalog_load(BdCatalog *c)
{
    char line[256];
    BdFile f;
    unsigned cap = 0;
    memset(c, 0, sizeof *c);
    if (bd_open(&f, "ecus.tsv")) return -1;
    while (bd_line(&f, line, sizeof line)) {
        char *p = line, *series, *proto, *addr, *var, *diag, *sgbd, *group, *name;
        BdEcuDef *d;
        if (field(&p, &series) || field(&p, &proto) || field(&p, &addr) || field(&p, &var) ||
            field(&p, &diag) || field(&p, &sgbd) || field(&p, &group)) continue;
        name = p;
        if (strlen(series) >= sizeof d->series || strlen(var) >= sizeof d->var ||
            strlen(sgbd) >= sizeof d->sgbd || strlen(group) >= sizeof d->group) continue;
        if (c->count == cap) {
            BdEcuDef *grown = (BdEcuDef *)realloc(c->row, (cap = cap ? cap * 2u : 256u) * sizeof *c->row);
            if (!grown) { bd_catalog_free(c); return -1; }
            c->row = grown;
        }
        d = &c->row[c->count++];
        memset(d, 0, sizeof *d);
        strcpy(d->series, series); d->proto = proto[0]; strcpy(d->var, var);
        strcpy(d->sgbd, sgbd); strcpy(d->group, group);
        strncpy(d->name, name, sizeof d->name - 1u);
        d->addr = (unsigned)strtoul(addr, NULL, 16);
        d->diag = (unsigned)strtoul(diag, NULL, 16);
    }
    if (!c->count) { bd_catalog_free(c); return -1; }
    return 0;
}

void bd_catalog_free(BdCatalog *c)
{
    free(c->row);
    c->row = NULL; c->count = 0;
}

int bd_series_has(const char *list, const char *series)
{
    if (!list) return 1;
    for (; *list; list += strlen(list) + 1u)
        if (!strcmp(list, series)) return 1;
    return 0;
}

const BdEcuDef *bd_catalog_find(const BdCatalog *c, char proto, unsigned addr,
                                unsigned diag, const char *var, const char *allowed)
{
    unsigned i;
    const BdEcuDef *fallback = NULL;
    for (i = 0; i < c->count; i++) {
        const BdEcuDef *d = &c->row[i];
        if (d->proto != proto || d->addr != addr || d->diag != diag || !bd_series_has(allowed, d->series))
            continue;
        if (proto == 'K' && strcmp(d->var, "*")) {
            if (!var || strcmp(d->var, var)) continue;
            return d;
        }
        if (!fallback) fallback = d;
    }
    return fallback;
}

unsigned bd_catalog_addresses(const BdCatalog *c, char proto, const char *allowed, unsigned *out, unsigned max)
{
    unsigned i, j, n = 0;
    for (i = 0; i < c->count; i++) {
        const BdEcuDef *d = &c->row[i];
        if (d->proto != proto || !bd_series_has(allowed, d->series)) continue;
        for (j = 0; j < n && out[j] != d->addr; j++) {}
        if (j < n || n == max) continue;
        for (j = n++; j && out[j - 1] > d->addr; j--) out[j] = out[j - 1];
        out[j] = d->addr;
    }
    return n;
}

static int catalog_text(const char *prefix, const char *sgbd, unsigned long code, char *out, unsigned cap)
{
    char name[32], line[BD_TEXT_MAX + 8], key[8];
    BdFile f;
    if (!sgbd || !*sgbd || !cap || strlen(sgbd) > 16u) return -1;
    snprintf(name, sizeof name, "%s%s.txt", prefix, sgbd);
    if (bd_open(&f, name)) return -1;
    sprintf(key, "%06lX", code & 0xffffffUL);
    while (bd_line(&f, line, sizeof line)) {
        if (strncmp(line, key, 6) || line[6] != '\t') continue;
        {
            unsigned n = (unsigned)strlen(line + 7);
            if (n >= cap) {
                n = cap - 1u;
                while (n && ((unsigned char)line[7 + n] & 0xc0u) == 0x80u) n--;
            }
            memcpy(out, line + 7, n); out[n] = 0;
        }
        return 0;
    }
    return -1;
}

int bd_catalog_text(const char *sgbd, unsigned long code, char *out, unsigned cap)
{
    return catalog_text("dtc-", sgbd, code, out, cap);
}

int bd_catalog_text_pl(const char *sgbd, unsigned long code, char *out, unsigned cap)
{
    return catalog_text("pl-dtc-", sgbd, code, out, cap);
}

static unsigned split(char *line, char **f, unsigned max)
{
    unsigned n = 0;
    char *p = line;
    while (n < max) {
        f[n++] = p;
        p = strchr(p, '\t');
        if (!p) break;
        *p++ = 0;
    }
    return n;
}

int bd_catalog_detail(const char *sgbd, unsigned long code, BdDetail *d)
{
    char name[32], line[300], key[8], *f[10];
    unsigned long ids[BD_DETAIL_UW];
    unsigned nids = 0, i, got = 0;
    int have_p = 0, have_m = 0, pass;
    BdFile fp;
    memset(d, 0, sizeof *d);
    if (!sgbd || !*sgbd || strlen(sgbd) > 16u) return -1;
    sprintf(name, "detail-%s.txt", sgbd);
    sprintf(key, "%06lX", code & 0xffffffUL);
    for (pass = 0; pass < 2; pass++) {
        if (bd_open(&fp, name)) return -1;
        while (bd_line(&fp, line, sizeof line)) {
            unsigned nf = split(line, f, 10);
            if (pass == 0 && f[0][0] == 'P' && nf >= 5) {
                d->hfk = atoi(f[1]); d->lz = atoi(f[2]); d->km = atoi(f[3]); d->uw = atoi(f[4]);
                have_p = 1;
            } else if (pass == 0 && f[0][0] == 'M' && nf >= 3 && (!strcmp(f[1], key) || (!have_m && !strcmp(f[1], "default")))) {
                char *p = f[2];
                nids = 0;
                while (*p && nids < BD_DETAIL_UW) {
                    ids[nids++] = strtoul(p, &p, 16);
                    if (*p == ',') p++;
                }
                have_m = !strcmp(f[1], key) ? 2 : 1;
            } else if (pass == 1 && f[0][0] == 'U' && nf >= 9) {
                unsigned long id = strtoul(f[1], NULL, 16);
                for (i = 0; i < nids; i++) {
                    BdUw *u;
                    if (ids[i] != id) continue;
                    u = &d->u[i];
                    u->width = (unsigned)atoi(f[2]); u->kind = atoi(f[3]);
                    u->mul = strtod(f[4], 0); u->div = strtod(f[5], 0); u->add = strtod(f[6], 0);
                    strncpy(u->unit, f[7], sizeof u->unit - 1u);
                    strncpy(u->name, f[8], sizeof u->name - 1u);
                    got++;
                }
            }
        }
        if (pass == 0 && (!have_p || !have_m)) {          /* no list for this fault: header only */
            if (!have_p) return -1;
            d->n = 0;
            return 0;
        }
    }
    if (got < nids) return -1;                            /* an id without a U line: refuse */
    d->n = nids;
    for (i = 0; i < nids; i++) if (!d->u[i].width || !d->u[i].div) return -1;
    return 0;
}

/* Polish ECU categories and exact labels. Unmapped labels remain original. */
typedef struct { const char *source, *pl; } PlText;
static const PlText pl_groups[] = {
    {"0032", "Sekwencyjna skrzynia biegów"},
    {"ABSKWP", "Układ ABS / DSC"},
    {"ACC", "Aktywny tempomat"},
    {"AFS", "Aktywny układ kierowniczy"},
    {"AHM", "Moduł przyczepy"},
    {"AIRBAG", "Sterownik poduszek powietrznych"},
    {"ALBVB", "Regulacja oparcia pasażera"},
    {"ALBVF", "Regulacja oparcia kierowcy"},
    {"ALC", "Adaptacyjne oświetlenie"},
    {"AMP", "Wzmacniacz audio"},
    {"ANTTU", "Tuner antenowy"},
    {"APM", "Pomocniczy moduł zasilania"},
    {"ARS", "Aktywna stabilizacja przechyłu"},
    {"ASA", "Aktywne sterowanie kierownicą"},
    {"ASD", "Aktywne kształtowanie dźwięku"},
    {"ASK", "Sterownik systemu audio"},
    {"BEHO", "Moduł pojazdu specjalnego"},
    {"BFH", "Tylny fotel pasażera"},
    {"BFS", "Fotel pasażera"},
    {"BPCM", "Sterownik akumulatora trakcyjnego"},
    {"BZM", "Panel konsoli środkowej"},
    {"BZMF", "Panel podłokietnika"},
    {"CANSIN", "Syrena i czujnik przechyłu"},
    {"CAS", "System dostępu / nadwozie"},
    {"CCC", "System multimedialny CCC/CIC"},
    {"CDC", "Zmieniarka CD"},
    {"CDCDSP", "Zmieniarka CD z DSP"},
    {"CEM", "Moduł Clean Energy"},
    {"CID", "Centralny wyświetlacz"},
    {"CIDF", "Tylny wyświetlacz"},
    {"CIDF2", "Tylny prawy wyświetlacz"},
    {"CIM", "Moduł integracji podwozia"},
    {"CSM", "Moduł współdzielenia pojazdu"},
    {"CVM", "Sterownik dachu kabrioletu"},
    {"DAB", "Tuner radia cyfrowego"},
    {"DSC", "Stabilizacja toru jazdy DSC"},
    {"DSM", "Moduł blokady postojowej"},
    {"DWA", "Alarm antykradzieżowy"},
    {"EC", "Centralny panel sterowania"},
    {"ECALL", "Moduł połączeń alarmowych"},
    {"ECF", "Tylny panel sterowania"},
    {"EDC", "Elektroniczna regulacja amortyzacji"},
    {"EDCSHL", "Amortyzator tylny lewy"},
    {"EDCSHR", "Amortyzator tylny prawy"},
    {"EDCSVL", "Amortyzator przedni lewy"},
    {"EDCSVR", "Amortyzator przedni prawy"},
    {"EGS", "Sterownik skrzyni biegów"},
    {"EHC", "Zawieszenie pneumatyczne"},
    {"EKK", "Elektryczna sprężarka klimatyzacji"},
    {"EKP", "Elektryczna pompa paliwa"},
    {"EMA_LI", "Lewy aktywny zwijacz pasa"},
    {"EMA_RE", "Prawy aktywny zwijacz pasa"},
    {"EME", "Elektronika silnika elektrycznego"},
    {"EME2", "Elektronika silnika elektrycznego 2"},
    {"EMF", "Elektryczny hamulec postojowy"},
    {"EMPI", "Falownik pompy elektrycznej"},
    {"EPS", "Elektryczne wspomaganie kierownicy"},
    {"FAH", "Tylny fotel kierowcy"},
    {"FAS", "Fotel kierowcy"},
    {"FBI", "Interfejs magistrali"},
    {"FLA", "Asystent świateł drogowych"},
    {"FRM", "Moduł elektroniki nadwozia"},
    {"FZD", "Panel funkcji dachu"},
    {"GHAS", "Regulowana blokada tylnej osi"},
    {"GWS", "Wybierak biegów"},
    {"GZAL", "Lewe doświetlanie kierunkowe"},
    {"GZAR", "Prawe doświetlanie kierunkowe"},
    {"HC", "Asystent zmiany pasa ruchu"},
    {"HCP", "Sterownik napędu hybrydowego"},
    {"HIM", "Interfejs napędu hybrydowego"},
    {"HKFM", "Tylny moduł funkcyjny"},
    {"HKL", "Sterownik klapy bagażnika"},
    {"HSR", "Sterownik skrętu tylnej osi"},
    {"HUD", "Wyświetlacz przezierny HUD"},
    {"IBOC", "Tuner radia cyfrowego US"},
    {"ICMQL", "Dynamika wzdłużna i poprzeczna"},
    {"ICMV", "Sterownik dynamiki pionowej"},
    {"ISPB", "Moduł komunikacji i głosu"},
    {"JBBF", "Moduł rozdzielczy Junction Box"},
    {"KAFAS", "Kamera systemów wspomagania"},
    {"KBM", "Moduł nadwozia"},
    {"KHI", "Interfejs słuchawek"},
    {"KLE", "Elektronika ładowania"},
    {"KLIMA", "Sterownik klimatyzacji"},
    {"KLIMA2", "Tylna klimatyzacja"},
    {"KLIMA3", "Tylna klimatyzacja"},
    {"KOMBI", "Zestaw wskaźników"},
    {"LDM", "Sterownik dynamiki jazdy"},
    {"LDM2", "Sterownik dynamiki wzdłużnej"},
    {"LHM_L", "Moduł lewego reflektora"},
    {"LHM_R", "Moduł prawego reflektora"},
    {"LIM", "Interfejs ładowania akumulatora"},
    {"LM", "Moduł oświetlenia"},
    {"LMV", "Rozdział momentu napędowego"},
    {"MCPA", "Sterownik silnika elektrycznego A"},
    {"MCPB", "Sterownik silnika elektrycznego B"},
    {"MMC", "Zmieniarka multimedialna"},
    {"MMCDSP", "Zmieniarka multimedialna DSP"},
    {"MMI", "System multimedialny"},
    {"MMIF", "Tylny interfejs multimedialny"},
    {"MMIFC", "Tylna brama MOST/CAN"},
    {"MOSTGW", "Brama MOST/CAN"},
    {"MOTOR", "Sterownik silnika"},
    {"MOTOR2", "Drugi sterownik silnika"},
    {"NAV", "System nawigacji"},
    {"NIVI", "System noktowizyjny"},
    {"NVC", "Kamera noktowizyjna"},
    {"NVE", "Sterownik noktowizji"},
    {"PCU", "Sterownik zasilania"},
    {"PDC", "Czujniki parkowania"},
    {"PGS", "System bezkluczykowy"},
    {"PMA", "Asystent parkowania"},
    {"POW", "Moduł zasilania"},
    {"QSG", "Rozdział momentu tylnej osi"},
    {"RADIO", "Tuner radiowy"},
    {"RDC", "Kontrola ciśnienia opon"},
    {"RE_EME", "Falownik generatora"},
    {"RFK", "Kamera cofania"},
    {"RK_HL", "Moduł tylnego lewego koła"},
    {"RK_HR", "Moduł tylnego prawego koła"},
    {"RK_VL", "Moduł przedniego lewego koła"},
    {"RK_VR", "Moduł przedniego prawego koła"},
    {"RLS", "Czujnik deszczu i światła"},
    {"RSE", "Multimedia tylnych siedzeń"},
    {"SASL", "Moduł lewego słupka A"},
    {"SASR", "Moduł prawego słupka A"},
    {"SBA", "Sterownik hamulców SBA"},
    {"SBSL", "Moduł lewego słupka B"},
    {"SBSL2", "Moduł lewego słupka B"},
    {"SBSR", "Moduł prawego słupka B"},
    {"SBSR2", "Moduł prawego słupka B"},
    {"SCR", "Redukcja katalityczna SCR"},
    {"SECUR1", "Moduł pojazdu opancerzonego 1"},
    {"SECUR2", "Moduł pojazdu opancerzonego 2"},
    {"SFZ", "Centralny moduł pojazdu"},
    {"SHD", "Sterownik szyberdachu"},
    {"SHZH", "Ogrzewanie postojowe"},
    {"SIM", "Moduł bezpieczeństwa / poduszek"},
    {"SINE", "Syrena i czujnik przechyłu"},
    {"SME", "Elektronika zarządzania akumulatorem"},
    {"SMES1", "Moduł podrzędny akumulatora 1"},
    {"SMES2", "Moduł podrzędny akumulatora 2"},
    {"SSBF", "Moduł fotela pasażera"},
    {"SSFA", "Moduł fotela kierowcy"},
    {"SSH", "Moduł tylnego fotela"},
    {"STVL", "Moduł przednich lewych drzwi"},
    {"STVL2", "Moduł przednich lewych drzwi"},
    {"STVR", "Moduł przednich prawych drzwi"},
    {"STVR2", "Moduł przednich prawych drzwi"},
    {"SVS", "System sterowania głosem"},
    {"SVT", "Sterownik Servotronic"},
    {"SZL", "Moduł kolumny kierowniczej"},
    {"TBX", "Moduł rozpoznawania dotyku iDrive"},
    {"TCM", "Sterownik skrzyni biegów"},
    {"TEL", "Moduł telefonu"},
    {"TFE", "Elektronika zbiornika paliwa"},
    {"TLC", "Asystent pasa ruchu"},
    {"TMBT", "Moduł drzwi pasażera"},
    {"TMBTH", "Moduł tylnych drzwi pasażera"},
    {"TMFT", "Moduł drzwi kierowcy"},
    {"TMFTH", "Moduł tylnych drzwi kierowcy"},
    {"TMS_L", "Sterownik lewego reflektora"},
    {"TMS_R", "Sterownik prawego reflektora"},
    {"TRSVC", "Kamery widoku otoczenia"},
    {"TVM", "Moduł telewizji"},
    {"VDC", "Sterownik dynamiki pionowej"},
    {"VGSG", "Sterownik skrzynki rozdzielczej"},
    {"VIDEO", "Moduł telewizji"},
    {"VSW", "Przełącznik wideo"},
    {"VVT", "Zmienny wznios zaworów, bank 1"},
    {"VVT2", "Zmienny wznios zaworów, bank 2"},
    {"WIM", "Moduł wycieraczek"},
    {"ZBE", "Centralny kontroler iDrive"},
    {"ZBEF", "Tylny kontroler iDrive"},
    {"ZGM", "Brama komunikacyjna / nadwozie"},
    {"ZGW", "Centralna brama komunikacyjna"},
    {"ZINS", "Dodatkowe wskaźniki Chrono"},
};
static const PlText pl_ecu_exact[] = {
    {"Airbag-Elektronik (Conti)", "Sterownik poduszek (Continental)"},
    {"Dieselelektronik DDE 7.01 4 Zylinder N47 TU uL/oL", "Sterownik diesla DDE 7.01 N47 TU"},
    {"Dieselelektronik DDE 7.2 4 Zylinder N47 TU", "Sterownik diesla DDE 7.2 N47 TU"},
    {"Klimaautomatik 1-zonig", "Klimatyzacja jednostrefowa"},
    {"Klimaautomatik 1-zonig, F25-LCI/F26", "Klimatyzacja 1-strefowa F25 LCI/F26"},
    {"Klimaautomatik 2-zonig", "Klimatyzacja dwustrefowa"},
    {"Klimaautomatik 2-zonig, F25-LCI/F26", "Klimatyzacja 2-strefowa F25 LCI/F26"},
    {"Motorelektronik ME V 17.2.4 4 Zylinder N20", "Sterownik benzynowy MEVD 17.2.4 N20"},
    {"Radio 1.2", "Radio 1.2"},
};
/* Exact, context-independent descriptions also apply to other ECUs. */
static const PlText pl_common[] = {
    {"Energiesparmode aktiv", "Aktywny tryb oszczędzania energii"},
    {"Energiesparmode - aktiv", "Aktywny tryb oszczędzania energii"},
    {"Dummy-Fehlerspeichereintrag im Komponentenfehlerbereich nur fur Testzwecke", "Testowy wpis pamięci błędów komponentów"},
    {"Dummy-Fehlerspeichereintrag im Netzwerkfehlerbereich nur fur Testzwecke", "Testowy wpis pamięci błędów sieci"},
    {"Dummy-Fehlerspeichereintrag im Netzwerkfehlerbereich nur fuer Testzwecke", "Testowy wpis pamięci błędów sieci"},
    {"Diagnosemaster - Dummy Application DTC", "Testowy kod DTC aplikacji modułu diagnostycznego"},
    {"unbekannter Fehlerort", "Nieznane miejsce usterki"},
    {"K-CAN Control Module Bus OFF", "Sterownik K-CAN: stan Bus Off"},
    {"BODY-CAN Control Module Bus OFF", "Sterownik BODY-CAN: stan Bus Off"},
    {"K-CAN Physikalischer Busfehler", "Błąd fizyczny magistrali K-CAN"},
};
static const PlText pl_detail[] = {
    {"Absolutdruck vor Turbine", "Ciśnienie przed turbiną"},
    {"Abstellzeit", "Czas postoju"},
    {"Aussentemperatur", "Temperatura zewnętrzna"},
    {"Batteriespannung", "Napięcie akumulatora"},
    {"Batteriespannung von IBS gemessen", "Napięcie akumulatora (IBS)"},
    {"Batteriestrom", "Prąd akumulatora"},
    {"Batteriestrom von IBS gemessen", "Prąd akumulatora (IBS)"},
    {"Batterietemperatur", "Temperatura akumulatora"},
    {"Bordnetzspannung - Sollwert", "Napięcie instalacji - zadane"},
    {"Erfasste Batteriespannung (1 Byte)", "Zmierzone napięcie akumulatora"},
    {"Fahrzeuggeschwindigkeit", "Prędkość pojazdu"},
    {"Generatorstrom", "Prąd alternatora"},
    {"Kraftstofftemperatur", "Temperatura paliwa"},
    {"Kraftstoffvolumen", "Objętość paliwa"},
    {"Kuhlmitteltemperatur", "Temperatura płynu chłodzącego"},
    {"Ladedruck", "Ciśnienie doładowania"},
    {"Luftmasse", "Masa powietrza"},
    {"Motordrehzahl", "Prędkość obrotowa silnika"},
    {"Olaschemasse", "Masa popiołu olejowego"},
    {"Pedalwertgeberposition", "Położenie pedału przyspieszenia"},
    {"Raildruck", "Ciśnienie paliwa w szynie"},
    {"Regenerationsstatus", "Stan regeneracji"},
    {"Russmasse", "Masa sadzy"},
    {"Spannung EKP", "Napięcie pompy paliwa"},
    {"Status - Entladung", "Stan rozładowania"},
    {"Umgebungstemperatur", "Temperatura otoczenia"},
};

static const char *pl_find(const PlText *table, unsigned n, const char *source)
{
    unsigned i;
    for (i = 0; i < n; i++) if (!strcmp(table[i].source, source)) return table[i].pl;
    return NULL;
}
#define PL_FIND(table, source) pl_find(table, sizeof table / sizeof table[0], source)
const char *bd_catalog_pl_ecu(const BdEcuDef *d)
{
    const char *name = PL_FIND(pl_ecu_exact, d->name);
    if (!name && strlen(d->group) > 2) name = PL_FIND(pl_groups, d->group + 2);
    return name ? name : d->name;
}
const char *bd_catalog_pl_detail(const char *name)
{
    const char *pl = PL_FIND(pl_detail, name);
    return pl ? pl : name;
}

const char *bd_catalog_pl_common(const char *original)
{
    return PL_FIND(pl_common, original);
}
