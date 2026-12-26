function (event, funcs) {
    // SPDX-License-Identifier: GPL-3.0-only
    // Fart Machine One's screen, ported from the firmware's ui.c and cartoon.h, plus the
    // keys that give each note its sound: tap a note, then its sound and its tuning.
    // One anonymous function, ES5, as mod-ui expects. The state lives in event.data.

    var PUFF_MS = 480, ANIM_MS = 40, PUFFS = 4, REACT_MS = 160, MESSAGE_MS = 1400, HOLD_MS = 1000, PAD_MS = 60;
    var NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
    var NOTE_PORTS = ['note_c', 'note_cs', 'note_d', 'note_ds', 'note_e', 'note_f', 'note_fs', 'note_g', 'note_gs', 'note_a', 'note_as', 'note_b'];
    var TUNE_PORTS = NOTE_PORTS.map(function (port) { return port.replace('note', 'tune'); });
    var NAMES = ['TOOT', 'TRUMP', 'PFFT', 'RASPBERRY', 'WIND', 'FLATULENCE', 'BOTTOM BURP', 'AIR BISCUIT', 'RIPPER', 'SBD'];

    // Terminus by Dimitar Toshkov Zhekov, SIL OFL 1.1: one byte a row, only the characters used here.
    var FONT_CHARS = " %+-./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZms#requlnc";
    var FONT_XS = { h: 12, w: 6, rows:
        '000000000000000000000000000048a85010202854480000000000002020f82020000000000000000000f80000000000' +
        '0000000000000000202000000000080810102020404000000000708898a8c88888700000000020602020202020700000' +
        '000070888808102040f8000000007088083008088870000000000818284888f8080800000000f88080f0080888700000' +
        '0000708080f08888887000000000f8080810102020200000000070888870888888700000000070888888780808700000' +
        '000070888888f888888800000000f08888f0888888f000000000708880808080887000000000e0908888888890e00000' +
        '0000f88080f0808080f800000000f88080f0808080800000000070888080b888887000000000888888f8888888880000' +
        '00007020202020202070000000003810101010909060000000008890a0c0c0a090880000000080808080808080f80000' +
        '000088d8a8a888888888000000008888c8a89888888800000000708888888888887000000000f0888888f08080800000' +
        '0000708888888888a87008000000f0888888f0a0908800000000708880700808887000000000f8202020202020200000' +
        '000088888888888888700000000088888850505020200000000088888888a8a8d8880000000088885020205088880000' +
        '0000888850502020202000000000f8081020408080f8000000000000f0a8a8a8a8a80000000000007880700808f00000' +
        '00005050f85050f850500000' +
        '00000000b8c0808080800000000000007088f88080780000000000007888888888780808000000008888888888780000' +
        '00006020202020202070000000000000f088888888880000000000007088808088700000' };
    var FONT_S = { h: 16, w: 8, rows:
        '000000000000000000000000000000000000649468081010202c524c00000000000000000010107c1010000000000000' +
        '000000000000007e00000000000000000000000000000000000010100000000000000404080810102020404000000000' +
        '00003c4242464a526242423c0000000000000818280808080808083e0000000000003c42420204081020407e00000000' +
        '00003c4242021c020242423c00000000000002060a1222427e0202020000000000007e4040407c020202423c00000000' +
        '00001c2040407c424242423c0000000000007e0202040408081010100000000000003c4242423c424242423c00000000' +
        '00003c424242423e020204380000000000003c424242427e424242420000000000007c4242427c424242427c00000000' +
        '00003c42424040404042423c000000000000784442424242424244780000000000007e40404078404040407e00000000' +
        '00007e4040407840404040400000000000003c424240404e4242423c000000000000424242427e424242424200000000' +
        '0000381010101010101010380000000000000e0404040404044444380000000000004244485060605048444200000000' +
        '00004040404040404040407e00000000000082c6aa9292828282828200000000000042424262524a4642424200000000' +
        '00003c42424242424242423c0000000000007c424242427c404040400000000000003c424242424242424a3c02000000' +
        '00007c424242427c504844420000000000003c4240403c020242423c000000000000fe10101010101010101000000000' +
        '00004242424242424242423c0000000000004242424242242424181800000000000082828282829292aac68200000000' +
        '000042422424181824244242000000000000828244442810101010100000000000007e02020408102040407e00000000' +
        '0000000000fc9292929292920000000000000000003e40403c02027c00000000' +
        '00002424247e24247e24242400000000' +
        '00000000005e6040404040400000000000000000003c42427e40403c0000000000000000003e42424242423e02020200' +
        '00000000004242424242423e000000000000301010101010101010380000000000000000007c42424242424200000000' +
        '00000000003c42404040423c00000000' };
    var FONT_B = { h: 16, w: 8, rows:
        '00000000000000000000000000000000000066d66c0c181830366b6600000000000000000018187e1818000000000000' +
        '00000000000000fe000000000000000000000000000000000000181800000000000006060c0c18183030606000000000' +
        '00007cc6c6cedef6e6c6c67c0000000000001838781818181818187e0000000000007cc6c6060c183060c0fe00000000' +
        '00007cc6c6063c0606c6c67c000000000000060e1e3666c6fe060606000000000000fec0c0c0fc060606c67c00000000' +
        '00003c60c0c0fcc6c6c6c67c000000000000fe06060c0c18183030300000000000007cc6c6c67cc6c6c6c67c00000000' +
        '00007cc6c6c6c67e06060c780000000000007cc6c6c6c6fec6c6c6c6000000000000fcc6c6c6fcc6c6c6c6fc00000000' +
        '00007cc6c6c0c0c0c0c6c67c000000000000f8ccc6c6c6c6c6c6ccf8000000000000fec0c0c0f8c0c0c0c0fe00000000' +
        '0000fec0c0c0f8c0c0c0c0c00000000000007cc6c6c0c0dec6c6c67c000000000000c6c6c6c6fec6c6c6c6c600000000' +
        '00003c18181818181818183c0000000000001e0c0c0c0c0c0ccccc78000000000000c6c6ccd8f0f0d8ccc6c600000000' +
        '0000c0c0c0c0c0c0c0c0c0fe00000000000082c6eefed6c6c6c6c6c6000000000000c6c6c6e6f6decec6c6c600000000' +
        '00007cc6c6c6c6c6c6c6c67c000000000000fcc6c6c6c6fcc0c0c0c00000000000007cc6c6c6c6c6c6c6de7c06000000' +
        '0000fcc6c6c6c6fcf0d8ccc60000000000007cc6c0c07c0606c6c67c000000000000ff18181818181818181800000000' +
        '0000c6c6c6c6c6c6c6c6c67c000000000000c6c6c6c6c66c6c6c3838000000000000c6c6c6c6c6d6feeec68200000000' +
        '0000c6c66c6c38386c6cc6c6000000000000c3c366663c1818181818000000000000fe06060c183060c0c0fe00000000' +
        '0000000000fcd6d6d6d6d6d60000000000000000007ec0c07c0606fc00000000' +
        '00006c6c6cfe6c6cfe6c6c6c00000000' +
        '0000000000def0e0c0c0c0c00000000000000000007cc6c6fec0c07c0000000000000000007ec6c6c6c6c67e06060600' +
        '0000000000c6c6c6c6c6c67e0000000000003818181818181818183c000000000000000000fcc6c6c6c6c6c600000000' +
        '00000000007cc6c0c0c0c67c00000000' };

    // The FM-1's screen holds RGB565, so colours lose their low bits first.
    function rgb(r, g, b) {
        return 'rgb(' + Math.floor((r >> 3) * 255 / 31) + ',' + Math.floor((g >> 2) * 255 / 63) + ',' + Math.floor((b >> 3) * 255 / 31) + ')';
    }
    var PAPER = rgb(251, 244, 222), INK = rgb(37, 48, 62), SKIN = rgb(247, 177, 120), SHIRT = rgb(103, 183, 145),
        PUFF = rgb(187, 207, 168), WISP = rgb(221, 225, 194), MINT = rgb(179, 211, 192), WHITE = rgb(255, 255, 255);

    var ui = event.data;

    // ---- canvas primitives (gfx.c) ----

    function rect(x, y, w, h, colour) { ui.g.fillStyle = colour; ui.g.fillRect(x, y, w, h); }

    function line(x0, y0, x1, y1, colour) {
        var dx = Math.abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -Math.abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy, e2;
        for (;;) {
            rect(x0, y0, 1, 1, colour);
            if (x0 === x1 && y0 === y1) return;
            e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    function centred(x, w, y, font, text, colour) {
        var i, r, c, at, bits;
        x += (w - text.length * font.w) >> 1;
        for (i = 0; i < text.length; i++, x += font.w) {
            at = FONT_CHARS.indexOf(text.charAt(i)) * font.h * 2;
            for (r = 0; r < font.h; r++) {
                bits = parseInt(font.rows.substr(at + r * 2, 2), 16);
                for (c = 0; bits; c++, bits = (bits << 1) & 255)
                    if (bits & 128) rect(x + c, y + r, 1, 1, colour);
            }
        }
    }

    // ---- the cartoon (cartoon.h), in the 240 x 120 strip that starts at y = 30 ----

    function oval(cx, cy, rx, ry, colour) {
        var y, x = 0;
        for (y = -ry; y <= 0; y++) {
            while (x < rx && (x + 1) * (x + 1) * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) x++;
            rect(cx - x, cy + y, 2 * x + 1, 1, colour);
            if (y) rect(cx - x, cy - y, 2 * x + 1, 1, colour);
        }
    }

    function outlined(x, y, rx, ry, fill) { oval(x, y, rx, ry, INK); oval(x, y, rx - 2, ry - 2, fill); }

    function puff(age, slot) {
        var phase = Math.floor(age / ANIM_MS), x = 100 - phase * 4, y = 84 - (phase >> 1) + (slot % 2) * 4,
            r = 4 + phase, half = r >> 1, ink = phase < 7 ? PUFF : WISP;
        if (phase < 8) {
            oval(x, y, r + 5, half + 3, ink);
            oval(x - 6, y - 6, half + 3, half + 3, ink);
            oval(x + 4, y - 7, half + 2, half + 2, ink);
            oval(x - 4, y + 3, half + 3, half + 2, ink);
            oval(x - 4, y - 5, 2, 2, PAPER);
        } else {
            oval(x - 8, y - 8, 5, 4, ink);
            oval(x + 7, y - 4, 4, 3, ink);
            oval(x, y + 6, 6, 3, ink);
        }
        if (phase < 3) {
            line(106, 80, 111, 78, PUFF);
            line(106, 89, 112, 90, PUFF);
        }
    }

    function man(reacting) {
        oval(139, 113, 37, 4, rgb(225, 215, 187));                  // shadow
        ui.g.translate(0, reacting ? -2 : 0);
        outlined(128, 101, 7, 13, SKIN);                            // legs, shoes
        outlined(152, 101, 7, 13, SKIN);
        oval(130, 111, 12, 5, INK);
        oval(156, 111, 12, 5, INK);
        outlined(147, 47, 9, 12, SKIN);                             // neck, shirt, shorts
        outlined(142, 74, 31, 30, SHIRT);
        oval(141, 94, 26, 10, INK);
        rect(118, 90, 47, 9, INK);
        line(142, 97, 142, 103, PAPER);
        oval(146, 74, 21, 17, rgb(123, 201, 160));
        outlined(162, 72, 8, 16, SKIN);                             // arm, sleeve, hand
        oval(160, 61, 10, 8, INK);
        oval(160, 60, 8, 6, SHIRT);
        oval(164, 84, 6, 6, SKIN);
        line(166, 84, 166, 88, rgb(208, 129, 88));
        oval(146, 27, 21, 22, INK);                                 // head, hair, ear, nose, cheek
        outlined(149, 32, 19, 20, SKIN);
        oval(143, 15, 16, 8, INK);
        oval(131, 25, 5, 11, INK);
        outlined(133, 35, 5, 7, SKIN);
        outlined(168, 33, 7, 5, SKIN);
        oval(163, 39, 5, 3, rgb(234, 137, 105));
        if (reacting) {
            line(153, 27, 157, 29, INK);
            line(157, 29, 152, 31, INK);
            oval(160, 43, 3, 4, INK);
        } else {
            oval(156, 28, 2, 3, INK);
            line(153, 21, 159, 22, INK);
            line(154, 42, 158, 45, INK);
            line(158, 45, 164, 42, INK);
        }
        line(139, 8, 143, 4, INK);                                  // hair flick
        line(143, 4, 148, 8, INK);
        ui.g.translate(0, reacting ? 2 : 0);
    }

    // ---- the screen's strips (ui.c) ----

    function drawHeader() {
        rect(0, 0, 240, 30, INK);
        centred(0, 240, 7, FONT_B, 'Frequlence', PAPER);
    }

    function drawScene(now) {
        var i, age, reacting = false;
        ui.g.save();
        ui.g.beginPath();
        ui.g.rect(0, 30, 240, 120);
        ui.g.clip();
        ui.g.translate(0, 30);
        rect(0, 0, 240, 120, PAPER);
        for (i = 0; i < PUFFS; i++) {
            if (ui.puffs[i] === null) continue;
            age = now - ui.puffs[i];
            if (age >= PUFF_MS) { ui.puffs[i] = null; continue; }
            puff(age, i);
            if (age < REACT_MS) reacting = true;
        }
        man(reacting);
        ui.g.restore();
    }

    function drawCaption() {
        rect(0, 150, 240, 28, PAPER);
        if (ui.message) {
            centred(0, 240, 151, FONT_XS, ui.message[0], INK);
            centred(0, 240, 164, FONT_XS, ui.message[1], INK);
        } else {
            centred(0, 240, 154, FONT_S, ui.caption, INK);
        }
    }

    function drawControls() {
        var labels = ['1 REV', '2 DELAY', '3 TIME', '4 RPTS'], symbols = ['reverb', 'delay', 'time', 'repeats'], k;
        rect(0, 178, 240, 46, INK);
        for (k = 0; k < 4; k++) {
            if (k) rect(k * 60, 186, 1, 31, rgb(76, 91, 100));
            centred(k * 60, 60, 185, FONT_XS, labels[k], MINT);
            centred(k * 60, 60, 202, FONT_XS, Math.round(ui.port[symbols[k]]) + (k === 2 ? 'ms' : '%'), WHITE);
        }
    }

    function drawStatus() {
        var status = ui.port.status, step = ui.port.step;
        var text = ['STOP ', 'PLAY ', 'REC '][status] + Math.round(ui.port.tempo) + ' BPM';
        if (status && step) text += (step < 10 ? ' 0' : ' ') + step + '/16';
        rect(0, 224, 240, 16, INK);
        centred(0, 240, 226, FONT_XS, text, status === 2 ? rgb(255, 162, 130) : MINT);
        ui.icon.find('[fmo-button="play"]').toggleClass('lit', status > 0);
        ui.icon.find('[fmo-button="rec"]').toggleClass('lit', status === 2);
    }

    // ---- animation: runs only while a puff is on screen ----

    function animate() {
        var now = Date.now(), i, busy = false;
        drawScene(now);
        for (i = 0; i < PUFFS; i++) if (ui.puffs[i] !== null) busy = true;
        ui.timer = busy ? setTimeout(animate, ANIM_MS) : null;
    }

    function redrawScene() {
        if (ui.timer) clearTimeout(ui.timer);
        animate();
    }

    function noteName(note) { return NOTES[note % 12] + (Math.floor(note / 12) - 1); }

    // note: the MIDI number that set it off, 0 for a pad, a footswitch or the loop.
    function showHit(sound, note) {
        ui.puffs[ui.nextPuff] = Date.now();
        ui.nextPuff = (ui.nextPuff + 1) % PUFFS;
        ui.caption = (note ? noteName(note) + ' ' : '') + NAMES[sound];
        if (ui.chosen === null) ui.message = null;
        drawCaption();
        redrawScene();
        flash(sound);
        if (note) lightKey(note);
    }

    function flash(sound) {
        var pad = ui.icon.find('[fmo-sound="' + (sound + 1) + '"]');
        clearTimeout(ui.flash[sound]);
        pad.addClass('lit');
        ui.flash[sound] = setTimeout(function () { pad.removeClass('lit'); }, REACT_MS);
    }

    // ---- the note keys ----

    function key(n) { return ui.icon.find('[fmo-key="' + n + '"]'); }

    function drawKey(n) {
        key(n).find('.fmo-label').css('background-position', (-44 * ui.port[NOTE_PORTS[n]]) + 'px 0');
        key(n).find('.fmo-tuning').css('background-position', (-44 * ui.port[TUNE_PORTS[n]]) + 'px 0');
        if (ui.chosen === n) mark(n);
    }

    // The keyboard runs from C3 to C5; other notes show on the nearest key of the same name.
    function onKeyboard(note) {
        while (note < 48) note += 12;
        while (note > 72) note -= 12;
        return note;
    }

    // Light a note's key above and on the keyboard; null puts them out.
    function lightKey(note) {
        var n = note === null ? null : note % 12;
        clearTimeout(ui.keyTimer);
        ui.icon.find('[fmo-key], [fmo-piano]').removeClass('lit');
        if (n === null) return;
        key(n).addClass('lit');
        ui.icon.find('[fmo-note="' + onKeyboard(note) + '"]').addClass('lit');
        ui.keyTimer = setTimeout(function () { if (!ui.port.note) lightKey(null); }, REACT_MS);
    }

    function onNote(note) {
        ui.port.note = note;
        if (!note) return lightKey(null);
        lightKey(note);
        if (ui.port[NOTE_PORTS[note % 12]] || ui.chosen !== null) return;
        ui.caption = noteName(note) + ' OFF';
        drawCaption();
    }

    // Tap a note to choose it, again to let go of it. While it is chosen, the sounds and
    // tunings tapped are the note's, and each is played as a preview.
    function pressKey(el) {
        var n = Number(el.attr('fmo-key'));
        choose(ui.chosen === n ? null : n);
    }

    function choose(n) {
        ui.chosen = n;
        clearTimeout(ui.messageTimer);
        ui.message = null;
        mark(n);
        drawCaption();
    }

    // Outline the chosen note, its sound and its tuning, and say what they are.
    function mark(n) {
        var sound, tuning;
        ui.icon.find('[fmo-key], [fmo-sound], [fmo-tune]').removeClass('chosen');
        if (n === null) return;
        sound = ui.port[NOTE_PORTS[n]];
        tuning = ui.port[TUNE_PORTS[n]];
        key(n).addClass('chosen');
        ui.icon.find('[fmo-sound="' + sound + '"], [fmo-tune="' + tuning + '"]').addClass('chosen');
        ui.message = ['NOTE ' + NOTES[n] + ' PLAYS', sound ? NAMES[sound - 1] + (tuning ? ' IN ' + NOTES[tuning - 1] : ' ORIGINAL') : 'NOTHING'];
        drawCaption();
    }

    function assign(port, value) {
        var n = ui.chosen, sound;
        set(port, value);
        drawKey(n);
        sound = ui.port[NOTE_PORTS[n]];
        if (sound) playPad(sound, ui.port[TUNE_PORTS[n]]);
    }

    function pressTune(el) {
        if (ui.chosen !== null) assign(TUNE_PORTS[ui.chosen], Number(el.attr('fmo-tune')));
        else say('TAP A NOTE', 'TO TUNE ITS SOUND');
    }

    // ---- the keyboard: the key port holds the note while its key is down ----

    // Drawn at once, like the pads; the plugin's echo of the hit is skipped.
    function pressPiano(el) {
        var note = Number(el.attr('fmo-note')), sound = ui.port[NOTE_PORTS[note % 12]];
        clearTimeout(ui.pianoTimer);
        if (ui.port.key === note) set('key', 0);
        ui.pianoDown = true;
        ui.pianoAt = Date.now();
        onNote(note);
        if (sound) {
            ui.pressed.push(Date.now());
            showHit(sound - 1, note);
        }
        set('key', note);
    }

    // A quick tap still holds the port long enough for the plugin to see it.
    function releasePiano() {
        ui.pianoDown = false;
        clearTimeout(ui.pianoTimer);
        ui.pianoTimer = setTimeout(function () { set('key', 0); onNote(0); }, Math.max(0, PAD_MS - (Date.now() - ui.pianoAt)));
    }

    function bindPiano() {
        var keys = ui.icon.find('[fmo-piano]');
        bindPress(keys, pressPiano, releasePiano);
        keys.on('mouseenter', function () { if (ui.pianoDown) pressPiano(jQuery(this)); });
    }

    function drawInstrument() {
        ui.icon.find('[fmo-button="instrument"]').toggleClass('bass', ui.port.instrument > 0);
    }

    function clearPuffs() {
        ui.puffs = [null, null, null, null];
        redrawScene();
    }

    function say(first, second) {
        if (ui.chosen !== null) return;
        ui.message = [first, second];
        clearTimeout(ui.messageTimer);
        ui.messageTimer = setTimeout(function () { ui.message = null; drawCaption(); }, MESSAGE_MS);
        drawCaption();
    }

    // ---- values from the plugin, knobs and footswitches ----

    // "hit" packs the sound, a running count and the note: 1 + sound + 10 * (count % 100) + 1000 * note.
    // Pads are drawn the moment they are pressed, so their echo from the plugin is skipped.
    function onHit(value) {
        var sound, count, fresh, now = Date.now(), note = Math.floor(value / 1000);
        value = value % 1000;
        if (value < 1) return;
        sound = (value - 1) % 10;
        count = Math.floor((value - 1) / 10);
        fresh = ui.count === null ? 1 : (count - ui.count + 100) % 100;
        ui.count = count;
        while (ui.pressed.length && now - ui.pressed[0] > 1500) ui.pressed.shift();
        while (fresh > 0 && ui.pressed.length) { ui.pressed.shift(); fresh--; }
        for (fresh = Math.min(fresh, PUFFS); fresh > 0; fresh--) showHit(sound, note);
    }

    function onChange(symbol, value) {
        if (!(symbol in ui.port)) return;
        value = Number(value);
        if (symbol === 'hit') return onHit(Math.round(value));
        if (symbol === 'note') return onNote(Math.round(value));
        if (symbol === 'signal') return ui.icon.find('.fmo-signal').toggleClass('lit', value > 0.5);
        if (NOTE_PORTS.indexOf(symbol) >= 0 || TUNE_PORTS.indexOf(symbol) >= 0) {
            ui.port[symbol] = Math.round(value);
            return drawKey(Math.max(NOTE_PORTS.indexOf(symbol), TUNE_PORTS.indexOf(symbol)));
        }
        if (symbol === 'status' || symbol === 'step' || symbol === 'instrument') value = Math.round(value);
        if (symbol === 'clear') {
            if (value > 0) { clearPuffs(); say('LOOP CLEARED', 'READY TO RECORD'); }
            return;
        }
        if (symbol === 'status' && value === 0 && ui.port.status !== 0) clearPuffs();
        ui.port[symbol] = value;
        if (symbol === 'status' || symbol === 'step' || symbol === 'tempo') drawStatus();
        else if (symbol === 'instrument') drawInstrument();
        else if (symbol === 'sensitivity') say('SENSITIVITY', Math.round(value) + '%');
        else if (symbol === 'dry') say(ui.port.instrument ? 'YOUR BASS' : 'YOUR GUITAR', Math.round(value) + '%');
        else if (symbol === 'volume') say('VOLUME', (value > 0 ? '+' : '') + Math.round(value) + ' DB');
        else if (symbol !== 'play' && symbol !== 'rec') drawControls();
    }

    function set(symbol, value) {
        ui.port[symbol] = value;
        funcs.set_port_value(symbol, value);
    }

    // ---- pads and buttons, by mouse or touch ----

    // Calls down(element) on press and up(element) on release, wherever that happens.
    function bindPress(elements, down, up) {
        var touched = 0;
        elements.on('mousedown touchstart', function (e) {
            var el = jQuery(this);
            e.preventDefault();
            e.stopPropagation();
            if (e.type === 'touchstart') touched = Date.now();
            else if (Date.now() - touched < 1000) return;           // the mouse event a touch fakes
            el.addClass('down');
            down(el);
            jQuery(document).one(e.type === 'touchstart' ? 'touchend touchcancel' : 'mouseup', function () {
                el.removeClass('down');
                up(el);
            });
        });
    }

    function pressPad(el) {
        var sound = Number(el.attr('fmo-sound'));
        if (ui.chosen !== null) assign(NOTE_PORTS[ui.chosen], sound);
        else if (sound) playPad(sound, 0);
        else say('TAP A NOTE', 'TO SWITCH IT OFF');
    }

    // tuning: 0 as recorded, 1..12 = C..B. Both travel in the pad port.
    function playPad(sound, tuning) {
        var value = sound + 10 * tuning;
        clearTimeout(ui.padTimer);
        if (ui.port.pad === value) set('pad', 0);
        ui.pressed.push(Date.now());
        showHit(sound - 1, 0);
        set('pad', value);
        ui.padTimer = setTimeout(function () { set('pad', 0); }, PAD_MS);
    }

    // Tap REC to record, hold it for a second to clear the loop, as on the FM-1.
    function pressRec() {
        ui.held = false;
        ui.holdTimer = setTimeout(function () {
            ui.held = true;
            funcs.set_port_value('clear', 1);
            clearPuffs();
            say('LOOP CLEARED', 'READY TO RECORD');
        }, HOLD_MS);
    }

    function releaseRec() {
        clearTimeout(ui.holdTimer);
        if (!ui.held) set('rec', ui.port.rec ? 0 : 1);
    }

    function start() {
        var i;
        ui.icon = event.icon;
        ui.g = ui.icon.find('.fmo-screen')[0].getContext('2d');
        ui.port = { instrument: 0, sensitivity: 50, dry: 0, note: 0, signal: 0, key: 0, reverb: 15, delay: 0, time: 240, repeats: 25, tempo: 120, volume: 0,
                    play: 0, rec: 0, clear: 0, pad: 0, hit: 0, step: 0, status: 0 };
        for (i = 0; i < 12; i++) ui.port[NOTE_PORTS[i]] = ui.port[TUNE_PORTS[i]] = 0;
        for (i = 0; i < event.ports.length; i++)
            if (event.ports[i].symbol in ui.port) ui.port[event.ports[i].symbol] = Number(event.ports[i].value);
        ui.port.pad = ui.port.key = ui.port.note = 0;
        ui.puffs = [null, null, null, null];
        ui.nextPuff = 0;
        ui.caption = 'PLAY A NOTE';
        ui.chosen = null;
        ui.count = null;
        ui.message = null;
        ui.pressed = [];
        ui.flash = {};
        bindPress(ui.icon.find('[fmo-pad]'), pressPad, function () {});
        bindPress(ui.icon.find('[fmo-button="play"]'), function () { set('play', ui.port.play ? 0 : 1); }, function () {});
        bindPress(ui.icon.find('[fmo-button="rec"]'), pressRec, releaseRec);
        bindPress(ui.icon.find('[fmo-key]'), pressKey, function () {});
        bindPress(ui.icon.find('[fmo-tune]'), pressTune, function () {});
        bindPress(ui.icon.find('[fmo-button="instrument"]'), function () {
            set('instrument', ui.port.instrument ? 0 : 1);
            drawInstrument();
        }, function () {});
        bindPiano();
        for (i = 0; i < 12; i++) drawKey(i);
        drawInstrument();
        drawHeader();
        animate();
        drawCaption();
        drawControls();
        drawStatus();
    }

    if (event.type === 'start') start();
    else if (event.type === 'change' && event.symbol) onChange(event.symbol, event.value);
}
