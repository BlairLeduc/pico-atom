/* test_settings.c — the defaults, /atom/pico-atom.cfg's parser, and the
 * menu's save that edits it (settings.h, design.md §11.6, §11.7). Needs
 * no ROM.
 */

#include <string.h>

#include "settings.h"
#include "test_util.h"

static settings_status_t parse(settings_t *s, const char *text, unsigned *line) {
    settings_default(s);
    return settings_parse(s, text, strlen(text), line);
}

int main(void) {
    settings_t s, d;
    unsigned line;

    /* ---- the defaults are the machine's and the menu's ---------------- */
    settings_default(&d);
    {
        atom_config_t cfg;
        atom_config_default(&cfg);
        CHECK(memcmp(&d.machine, &cfg, sizeof cfg) == 0, "machine defaults are atom_config_default's");
        CHECK(d.mono && d.border && !d.dark_bg && d.status && d.volume == 8u &&
              d.backlight == 0u && d.turbo, "host defaults");
        CHECK(!d.keys[0] && !d.tape[0] && !d.drive[0][0] && !d.drive[1][0], "nothing inserted");
        CHECK(atom_clock_mhz(&d.machine) == 1u && !d.perf && strcmp(d.utility, "utility.rom") == 0,
              "1 MHz, no perf line, utility.rom in the socket (§13.1)");
        CHECK(d.host_mhz == 150u, "the host at its rated 150 MHz (§3.2)");
        static const uint8_t pb[8] = { 2, 3, 4, 5, 21, 28, SETTINGS_PB_NC, SETTINGS_PB_NC };
        CHECK(!d.port_b && memcmp(d.pb_gpio, pb, sizeof pb) == 0,
              "port B off, PB0-PB5 on the side header's pins (§7.4)");
    }

    /* ---- an empty file, and one of comments, change nothing ----------- */
    CHECK(parse(&s, "", &line) == SET_OK && line == 0, "empty");
    CHECK(memcmp(&s, &d, sizeof s) == 0, "empty changes nothing");
    CHECK(parse(&s, "# nothing\n\n   # indented\r\n", &line) == SET_OK && line == 0, "comments");
    CHECK(memcmp(&s, &d, sizeof s) == 0, "comments change nothing");

    /* ---- every setting ------------------------------------------------ */
    {
        const char *all =
            "# the README's example\r\n"
            "screen    = colour\r\n"
            "BORDER    = Off\r\n"
            "background = Dark\r\n"
            "status    = off\r\n"
            "backlight = 12\r\n"
            "volume    = 0\r\n"
            "keys      = cursor games\r\n"
            "tape      = cchuck.uef\r\n"
            "turbo     = off\r\n"
            "drive0    = games1.dsk\r\n"
            "drive1    = /atom/discs/My Disc.ssd\r\n"
            "upper_ram = off\r\n"
            "dos       = off\r\n"
            "clock     = 2\r\n"
            "utility   = AXR1.ROM\r\n"
            "perf      = on\r\n"
            "host_clock = 300\r\n";
        CHECK(parse(&s, all, &line) == SET_OK && line == 0, "every setting: line %u", line);
        CHECK(!s.mono && !s.border && s.dark_bg && !s.status && s.backlight == 12u &&
              s.volume == 0u && !s.turbo, "host");
        CHECK(strcmp(s.keys, "CURSOR GAMES") == 0, "keys uppercased, spaces kept: %s", s.keys);
        CHECK(strcmp(s.tape, "cchuck.uef") == 0, "tape: %s", s.tape);
        CHECK(strcmp(s.drive[0], "games1.dsk") == 0, "drive0: %s", s.drive[0]);
        CHECK(strcmp(s.drive[1], "/atom/discs/My Disc.ssd") == 0, "drive1: %s", s.drive[1]);
        CHECK(!s.machine.upper_ram && !s.machine.atomdos, "machine");
        CHECK(s.machine.via_fitted && s.machine.text_space, "the rest of the machine kept");
        CHECK(s.machine.clock_mhz == 2u && strcmp(s.utility, "AXR1.ROM") == 0 && s.perf,
              "clock %u, utility %s, perf", s.machine.clock_mhz, s.utility);
        CHECK(s.host_mhz == 300u, "host_clock %u", s.host_mhz);
    }
    /* ---- the time zone, a POSIX TZ string (§11.1) ---------------------- */
    CHECK(tz_local(&d.timezone, 1000000000) == 1000000000, "UTC by default");
    CHECK(parse(&s, "timezone = GMT0BST,M3.5.0/1,M10.5.0   # London\n", &line) == SET_OK &&
          tz_local(&s.timezone, 1783000000) == 1783000000 + 3600, "London in July");
    CHECK(parse(&s, "timezone = Europe/London\n", &line) == SET_BAD_VALUE && line == 1 &&
          memcmp(&s, &d, sizeof s) == 0, "a name is refused, and changes nothing");
    {
        /* The menu does not set it, so a save leaves its line alone. */
        const char *text = "timezone = EST5EDT  # home\nvolume = 8\n", *out;
        size_t n;
        CHECK(parse(&s, text, &line) == SET_OK, "parsed");
        s.volume = 3u;
        static const char want[] = "timezone = EST5EDT  # home\nvolume = 3\n";
        CHECK(settings_rewrite(text, strlen(text), &s, &out, &n) == SET_OK &&
              n == sizeof want - 1u && memcmp(out, want, n) == 0, "a save keeps it");
    }
    CHECK(parse(&s, "clock = 4\n", &line) == SET_OK && atom_clock_mhz(&s.machine) == 4u,
          "4 MHz, whatever the host clock (§12.1)");
    CHECK(parse(&s, "host_clock = 150\n", &line) == SET_OK && s.host_mhz == 150u, "150 MHz");
    CHECK(parse(&s, "utility = None\n", &line) == SET_OK && !s.utility[0], "an empty socket");
    CHECK(parse(&s, "clock = 1\n", &line) == SET_OK && s.machine.clock_mhz == 1u, "1 MHz"); 
    CHECK(parse(&s, "screen = mono\nkeys = Standard\n", &line) == SET_OK, "mono, standard");
    CHECK(s.mono && !s.keys[0], "mono, standard");
    CHECK(parse(&s, "screen = color\n", &line) == SET_OK && !s.mono, "American colour");
    CHECK(parse(&s, "tape =\ndrive0 =   \n", &line) == SET_OK && !s.tape[0], "empty means none");

    /* ---- comments after a value, as the README writes them ------------ */
    CHECK(parse(&s, "screen = colour   # or mono\r\n"
                    "volume = 3\t# 0-8\n"
                    "tape   =          # none\n", &line) == SET_OK && line == 0,
          "trailing comments: line %u", line);
    CHECK(!s.mono && s.volume == 3u && !s.tape[0], "trailing comments stripped");
    CHECK(parse(&s, "drive0 = /atom/discs/side#2.ssd # the second\n", &line) == SET_OK &&
          strcmp(s.drive[0], "/atom/discs/side#2.ssd") == 0,
          "a # inside a path is kept: %s", s.drive[0]);
    CHECK(parse(&s, "screen # = mono\n", &line) == SET_SYNTAX && line == 1,
          "a comment before the = leaves no value");

    /* ---- a bad line changes nothing, and the rest still apply --------- */
    {
        static const struct { const char *text; settings_status_t st; } bad[] = {
            { "screen mono\n",        SET_SYNTAX },
            { "= mono\n",             SET_SYNTAX },
            { "screen =\n",           SET_SYNTAX },
            { "colour = mono\n",      SET_UNKNOWN },
            { "screen = green\n",     SET_BAD_VALUE },
            { "border = yes\n",       SET_BAD_VALUE },
            { "background = grey\n",  SET_BAD_VALUE },
            { "volume = 9\n",         SET_BAD_VALUE },
            { "volume = -1\n",        SET_BAD_VALUE },
            { "volume = 99999999999\n", SET_BAD_VALUE },
            { "backlight = 0\n",      SET_BAD_VALUE },
            { "backlight = 16\n",     SET_BAD_VALUE },
            { "field_hz = 60\n",     SET_UNKNOWN },   /* a constant (§16) */
            { "clock = 3\n",          SET_BAD_VALUE },  /* not offered (§12.1) */
            { "clock = 8\n",          SET_BAD_VALUE },
            { "host_clock = 200\n",   SET_BAD_VALUE },  /* the panel's SPI (§3.2) */
            { "host_clock = 133\n",   SET_BAD_VALUE },
            { "host_clock = 3000\n",  SET_BAD_VALUE },
            { "clock = 0\n",          SET_BAD_VALUE },
            { "clock = 1MHz\n",       SET_BAD_VALUE },
            { "utility = /atom/roms/axr1.rom\n", SET_BAD_VALUE },   /* a name, in /atom/roms/ */
            { "utility =\n",          SET_SYNTAX },
            { "perf = yes\n",         SET_BAD_VALUE },
            { "keys = A NAME LONGER THAN 16\n", SET_TOO_LONG },
        };
        for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
            settings_status_t st = parse(&s, bad[i].text, &line);
            CHECK(st == bad[i].st && line == 1, "%s-> %s, line %u", bad[i].text,
                  settings_status_str(st), line);
            CHECK(memcmp(&s, &d, sizeof s) == 0, "%schanged something", bad[i].text);
        }
    }
    {
        const char *mixed = "volume = 3\nvolume = 5\nscreen = sepia\nborder = off\n";
        CHECK(parse(&s, mixed, &line) == SET_DUPLICATE && line == 2, "first problem: line %u", line);
        CHECK(s.volume == 3u && s.mono && !s.border, "good lines apply around the bad ones");
    }
    {
        /* A value refused does not count as given, so a later line may
         * still set it. */
        CHECK(parse(&s, "volume = 11\nvolume = 4\n", &line) == SET_BAD_VALUE && line == 1, "retry");
        CHECK(s.volume == 4u, "the good line applies");
    }
    {
        char text[ATOM_PATH_MAX + 16];
        memcpy(text, "tape = ", 7);
        memset(text + 7, 'a', ATOM_PATH_MAX);
        text[7 + ATOM_PATH_MAX] = 0;
        CHECK(parse(&s, text, &line) == SET_TOO_LONG && !s.tape[0], "path longer than ATOM_PATH_MAX");

        char huge[400];
        memset(huge, 'x', sizeof huge - 1);
        huge[sizeof huge - 1] = 0;
        CHECK(parse(&s, huge, &line) == SET_TOO_LONG && line == 1, "line too long");
    }
    {
        const char nul[] = "screen = colour\0\nborder = off\n";
        settings_default(&s);
        CHECK(settings_parse(&s, nul, sizeof nul - 1, &line) == SET_SYNTAX && line == 1, "NUL");
        CHECK(s.mono && !s.border, "the NUL line is refused, the next applies");
    }

    /* ---- the menu's save edits the file (§11.6) ------------------------- */
    const char *out;
    size_t out_len;
#define REWRITE(text, set) settings_rewrite(text, strlen(text), set, &out, &out_len)
#define IS(want) (out_len == strlen(want) && memcmp(out, want, out_len) == 0)

    /* Nothing to say: an empty file, or none, stays empty. */
    CHECK(REWRITE("", &d) == SET_OK && out_len == 0, "defaults into an empty file: %zu", out_len);

    /* The user's file, CRLF, with comments, a bad line and a stranger. */
    {
        const char *file =
            "# my PicoCalc\r\n"
            "  screen = color      # the colour board\r\n"
            "volume = 11\r\n"
            "tape =          # none\r\n"
            "turbo = off\r\n"
            "frobnicate = yes\r\n"
            "\r\n"
            "keys = cursor games\r\n"
            "drive0 = /atom/discs/games1.dsk # disc\r\n";
        settings_default(&s);
        CHECK(settings_parse(&s, file, strlen(file), &line) == SET_BAD_VALUE && line == 3, "setup");
        /* What the menu changed: mono, volume, a tape in the deck, and a
         * disc taken out of drive 0 and put in drive 1. */
        s.mono = true;
        s.volume = 5u;
        strcpy(s.tape, "NEW01.uef");
        strcpy(s.drive[0], "");
        strcpy(s.drive[1], "/atom/other/side#2.ssd");
        CHECK(REWRITE(file, &s) == SET_OK, "rewrites");
        const char *want =
            "# my PicoCalc\r\n"
            "  screen = mono       # the colour board\r\n"
            "volume = 11\r\n"
            "tape = NEW01.uef # none\r\n"
            "turbo = off\r\n"
            "frobnicate = yes\r\n"
            "\r\n"
            "keys = cursor games\r\n"
            "drive0 =                        # disc\r\n"
            "volume = 5\r\n"
            "drive1 = /atom/other/side#2.ssd\r\n";
        CHECK(IS(want), "the user's file, edited:\n%.*s\nwanted:\n%s", (int)out_len, out, want);

        /* Saving again changes nothing more. */
        static char again[ATOM_SETTINGS_FILE_MAX];
        memcpy(again, out, out_len);
        size_t again_len = out_len;
        CHECK(settings_rewrite(again, again_len, &s, &out, &out_len) == SET_OK &&
              out_len == again_len && memcmp(out, again, out_len) == 0, "a second save is the same");
    }

    /* A value that already says the same stays as the user wrote it,
     * however it is spelt. */
    {
        const char *file = "screen = Color\nkeys = cursor games\ntape = /atom/tapes/CChuck.UEF\n";
        CHECK(parse(&s, file, &line) == SET_OK, "setup");
        strcpy(s.tape, "cchuck.uef");
        CHECK(REWRITE(file, &s) == SET_OK && IS(file), "unchanged: %.*s", (int)out_len, out);
    }

    /* Appended lines: only what differs from the default, with the
     * file's line ending, after a last line that had none. */
    {
        settings_default(&s);
        s.border = false;
        s.status = false;
        s.backlight = 9u;
        strcpy(s.keys, "GAMES");
        CHECK(REWRITE("# mine\r\nturbo = off", &s) == SET_OK &&
              IS("# mine\r\nturbo = off\r\nborder = off\r\nstatus = off\r\nbacklight = 9\r\n"
                 "keys = GAMES\r\n"), "appended: %.*s", (int)out_len, out);
        s.border = true;
        CHECK(REWRITE("border = off\n", &s) == SET_OK && strncmp(out, "border = on\n", 12) == 0,
              "back to the default is written where the file has it");
        s.keys[0] = 0;
        CHECK(REWRITE("keys = games\n", &s) == SET_OK && strstr(out, "keys = standard\n"),
              "the standard map is written by name");
    }

    /* The README's file, three columns: a value put in, one changed and
     * one taken out all leave the comments where they were. */
    {
        const char *file =
            "screen    = mono       # or colour\n"
            "tape      =            # a file in /atom/tapes/\n"
            "drive0    = games1.dsk # a disc image\n"
            "volume\t= 8\t# 0-8\n";
        CHECK(parse(&s, file, &line) == SET_OK, "setup");
        s.mono = false;
        strcpy(s.tape, "TAPE01.uef");
        s.drive[0][0] = 0;
        s.volume = 3u;
        const char *want =
            "screen    = colour     # or colour\n"
            "tape      = TAPE01.uef # a file in /atom/tapes/\n"
            "drive0    =            # a disc image\n"
            "volume\t= 3\t# 0-8\n";
        CHECK(REWRITE(file, &s) == SET_OK && IS(want), "columns kept:\n%.*s\nwanted:\n%s",
              (int)out_len, out, want);
        strcpy(s.tape, "A-MUCH-LONGER-NAME.uef");
        CHECK(REWRITE(file, &s) == SET_OK &&
              strstr(out, "tape      = A-MUCH-LONGER-NAME.uef # a file"),
              "a value too long for the column pushes its comment one space on:\n%.*s",
              (int)out_len, out);
    }

    /* The Machine page's keys and the perf line (§13.1): written as the
     * others are, in the order the README lists them; turbo is the
     * file's alone and never written. */
    {
        settings_default(&s);
        s.machine.upper_ram = false;
        s.machine.atomdos = false;
        s.machine.clock_mhz = 2u;
        strcpy(s.utility, "AXR1.ROM");
        s.perf = true;
        s.turbo = false;
        CHECK(REWRITE("", &s) == SET_OK &&
              IS("upper_ram = off\ndos = off\nclock = 2\nutility = AXR1.ROM\nperf = on\n"),
              "the machine appended: %.*s", (int)out_len, out);
        CHECK(REWRITE("utility = axr1.rom # the socket\nclock = 2\n", &s) == SET_OK &&
              IS("utility = axr1.rom # the socket\nclock = 2\nupper_ram = off\ndos = off\n"
                 "perf = on\n"),
              "a name in either case is left as written: %.*s", (int)out_len, out);
        s.utility[0] = 0;
        s.machine.clock_mhz = 1u;
        CHECK(REWRITE("utility = axr1.rom\nclock = 2\n", &s) == SET_OK &&
              strncmp(out, "utility = none\nclock = 1\n", 25) == 0,
              "an empty socket is none, and the clock goes back: %.*s", (int)out_len, out);
        s.machine.clock_mhz = 4u;
        s.host_mhz = 300u;
        CHECK(REWRITE("clock = 2\n", &s) == SET_OK &&
              IS("clock = 4\nupper_ram = off\ndos = off\nutility = none\nperf = on\n"
                 "host_clock = 300\n"),
              "4 MHz, and the host clock appended: %.*s", (int)out_len, out);
        s.host_mhz = 150u;
        CHECK(REWRITE("host_clock = 300 # fast\n", &s) == SET_OK &&
              strncmp(out, "host_clock = 150 # fast\n", 24) == 0,
              "and set back: %.*s", (int)out_len, out);
    }

    /* ---- VIA port B on the GPIOs (§7.4) -------------------------------- */
    {
        CHECK(parse(&s, "via_port_b = on\nvia_port_b_pins = GP9 nc gp0  gp28 NC gp20 gp1 gp8\n",
                    &line) == SET_OK && s.port_b, "on, with pins");
        static const uint8_t want[8] = { 9, SETTINGS_PB_NC, 0, 28, SETTINGS_PB_NC, 20, 1, 8 };
        CHECK(memcmp(s.pb_gpio, want, sizeof want) == 0, "every pin, in either case");
        static const char *const bad[] = {
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc\n",          /* seven */
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc nc nc\n",    /* nine  */
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc gp2\n",      /* twice */
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc gp6\n",      /* i2c1  */
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc gp29\n",
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc 8\n",
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc gp\n",
            "via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc gp100\n",
            "via_port_b = yes\n",
        };
        for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
            CHECK(parse(&s, bad[i], &line) != SET_OK && line == 1 &&
                  memcmp(s.pb_gpio, d.pb_gpio, sizeof s.pb_gpio) == 0 && !s.port_b,
                  "refused, and nothing changed: %s", bad[i]);
        }

        settings_default(&s);
        CHECK(REWRITE("", &s) == SET_OK && out_len == 0, "the defaults are not written");
        s.port_b = true;
        s.pb_gpio[0] = 21;
        s.pb_gpio[4] = SETTINGS_PB_NC;
        CHECK(REWRITE("", &s) == SET_OK &&
              IS("via_port_b = on\nvia_port_b_pins = gp21 gp3 gp4 gp5 nc gp28 nc nc\n"),
              "appended: %.*s", (int)out_len, out);
        CHECK(REWRITE("via_port_b_pins = gp2 gp3 gp4 gp5 gp21 gp28 nc nc # stick\n", &s) == SET_OK &&
              IS("via_port_b_pins = gp21 gp3 gp4 gp5 nc gp28 nc nc  # stick\nvia_port_b = on\n"),
              "edited in place, the comment in its column: %.*s", (int)out_len, out);
    }

    /* The backlight: left alone at 0, which is the southbridge's own. */
    {
        settings_default(&s);
        CHECK(REWRITE("backlight = 8 # dim\n", &s) == SET_OK && IS("backlight = 8 # dim\n"),
              "a backlight the menu never moved is left");
        s.backlight = 15u;
        CHECK(REWRITE("backlight = 8 # dim\n", &s) == SET_OK && IS("backlight = 15 # dim\n"),
              "one it moved is written");
    }

    /* Refusals leave nothing to write. */
    settings_default(&s);
    s.volume = 2u;
    CHECK(REWRITE("volume = 3\nborder = off\nvolume = 4\n", &s) == SET_DUPLICATE,
          "a key given twice refuses the save");
    CHECK(REWRITE("volume = 11\nvolume = 4\n", &s) == SET_OK &&
          IS("volume = 11\nvolume = 2\n"), "a refused line is not the key's: %.*s", (int)out_len, out);
    {
        static char big[ATOM_SETTINGS_FILE_MAX + 1];
        memset(big, '#', ATOM_SETTINGS_FILE_MAX - 4u);
        big[ATOM_SETTINGS_FILE_MAX - 4u] = '\n';
        big[ATOM_SETTINGS_FILE_MAX - 3u] = 0;
        CHECK(REWRITE(big, &s) == SET_TOO_LONG, "a result too long for the file refuses");
    }
    strcpy(s.tape, "/atom/tapes/a #1.uef");
    CHECK(REWRITE("", &s) == SET_MISMATCH, "a name the file cannot hold does not read back");

    /* What the port saves a path as. */
    {
        char n[ATOM_PATH_MAX];
        settings_card_name(SETTINGS_TAPE_DIR, "/atom/tapes/x.uef", n);
        CHECK(strcmp(n, "x.uef") == 0, "bare: %s", n);
        settings_card_name(SETTINGS_TAPE_DIR, "/atom/tapes/sub/x.uef", n);
        CHECK(strcmp(n, "/atom/tapes/sub/x.uef") == 0, "a subfolder keeps its path: %s", n);
        settings_card_name(SETTINGS_DISC_DIR, "/atom/tapes/x.uef", n);
        CHECK(strcmp(n, "/atom/tapes/x.uef") == 0, "another folder keeps its path: %s", n);
        settings_card_name(SETTINGS_DISC_DIR, "", n);
        CHECK(n[0] == 0, "none is none");
    }

    TEST_DONE();
}
