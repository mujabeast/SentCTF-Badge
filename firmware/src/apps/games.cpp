#include "games.h"
#include "assets/lions.h"

namespace sent {
static const char* const directions[] = {"UP", "DOWN", "BACK", "OK"};
static const char* const moves[] = {"ROCK", "PAPER", "CLAW"};
static const char* const prompts[][3] = {
    {"Eat the stars", "Four keys = steer", "Hold BACK to exit"},
    {"Remember the paws", "Copy the key order", "Hold BACK to exit"},
    {"Point at a rival", "OK fires a light", "Three lives each"},
    {"UP / DOWN to pick", "Both tap OK to lock", "Aim eyes together"},
    {"Meet, play & solve", "Level up your cub", "OK gives a treat"},
    {"Both open this game", "UP starts a spark", "OK passes it on"},
    {"Fly through clouds", "OK or UP to bounce", "Don't hit the rim"},
    {"Clear the bricks", "UP left  DOWN right", "Three balls"}
};

int Game::random(int bound) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return int(rng % uint32_t(bound));
}

void Game::begin(GameId game, uint32_t ms, uint32_t seed) {
    *this = Game{};
    id = game;
    now = ms;
    rng = seed ? seed : 42;
    if (id == Pet) phase = Run;
}

void Game::play(Data& db) {
    const GameId saved = id;
    const uint32_t ms = now;
    const uint32_t seed = rng;
    begin(saved, ms, seed);
    phase = Run;
    started = action = next = now;
    lastIncoming = now - 2000;
    switch (id) {
    case Snake:
        for (int i = 0; i < length; ++i) cells[i] = 6 * 24 + 12 - i;
        apple();
        next += 270;
        break;
    case Echo:
        repeatRound();
        break;
    case Glide:
        x = 100;
        y = 29 * 8;
        gap = 32;
        break;
    case Bricks:
        for (int i = 0; i < 36; ++i) cells[i] = 1;
        x = 63;
        y = 47;
        paddle = 51;
        vx = 2;
        vy = -2;
        break;
    case Rps:
        match = uint32_t(random(511) + 1);
        break;
    case Pet:
        score = db.xp();
        break;
    default:
        break;
    }
}

void Game::end(Data& db, bool victory) {
    if (phase == Over) return;
    phase = Over;
    win = victory;
    if (victory && db.wins < 65535) {
        ++db.wins;
        updated = true;
    }
    if (score > db.best[id]) {
        db.best[id] = uint16_t(std::min(65535, score));
        updated = true;
    }
}

void Game::apple() {
    int free = random(24 * 12 - length);
    for (int cell = 0; cell < 24 * 12; ++cell) {
        if (std::find(cells, cells + length, cell) != cells + length) continue;
        if (!free--) {
            fruit = cell;
            return;
        }
    }
}

void Game::snake(Data& db) {
    static constexpr int dx[] = {1, 0, -1, 0};
    static constexpr int dy[] = {0, 1, 0, -1};
    direction = queued;
    const int hx = cells[0] % 24 + dx[direction];
    const int hy = cells[0] / 24 + dy[direction];
    int head = hx + hy * 24;
    bool grow = head == fruit;
    int occupied = length - (grow ? 0 : 1);
    if (hx < 0 || hx >= 24 || hy < 0 || hy >= 12 ||
        std::find(cells, cells + occupied, head) != cells + occupied) {
        end(db, score >= 8);
        return;
    }
    memmove(cells + 1, cells, size_t(occupied) * sizeof(*cells));
    cells[0] = uint16_t(head);
    if (grow) {
        ++score;
        if (++length == countOf(cells)) {
            end(db, true);
            return;
        }
        apple();
    }
    next = now + std::max(90, 206 - score * 6);
}

void Game::flight(Data& db) {
    next = now + 46;
    vy = std::min(21, vy + 3);
    y += vy;
    x -= 2;
    if (x < -8) {
        x = 128;
        gap = 25 + random(25);
    }
    if (x == 14) ++score;
    int py = y / 8;
    if (py < 14 || py > 61 || (x < 29 && x > 10 && abs(py - gap) > 9)) end(db, score >= 4);
}

void Game::brick(Data& db) {
    next = now + 42;
    x += vx;
    y += vy;
    if (x <= 1 || x >= 125) {
        x = std::clamp(x, 1, 125);
        vx = -vx;
    }
    if (y <= 12) vy = 2;
    if (y >= 15 && y < 30 && x >= 4 && x < 124) {
        int at = (y - 15) / 5 * 12 + (x - 4) / 10;
        if (cells[at]) {
            cells[at] = 0;
            vy = -vy;
            if (++score == 36) end(db, true);
        }
    }
    if (vy > 0 && y >= 57 && y <= 60 && x + 1 >= paddle && x <= paddle + 24) {
        vy = -2;
        vx = (x < paddle + 12) ? -2 : 2;
    }
    if (y > 63) {
        if (--lives <= 0) {
            end(db, false);
            return;
        }
        x = paddle + 12;
        y = 52;
        vy = -2;
        next += 500;
    }
}

void Game::repeatRound() {
    phase = Show;
    cursor = 0;
    cells[level++] = uint16_t(random(4));
    echoKey = -1;
    next = now + 620;
}

void Game::decide(Data& db, int other) {
    if (phase != Locked || other < 0 || other > 2) return;
    opponent = other;
    bool victory = wrap(choice - opponent, 3) == 1;
    score = victory ? 2 : (opponent == choice ? 1 : 0);
    end(db, victory);
}

bool Game::input(Key k, Data& db, uint32_t ms) {
    now = ms;
    if (id == Tag && k == Down && phase != Intro) {
        showRanks = !showRanks;
        return true;
    }
    if (id == Tag && showRanks) {
        showRanks = false;
        return true;
    }
    if (phase == Intro || phase == Over) {
        if (k == Back) return false;
        if (k == Ok) play(db);
        return true;
    }
    if (k == Back && id != Snake && id != Echo) return false;
    switch (id) {
    case Snake: {
        const int map[] = {3, 1, 2, 0};
        if (k <= Ok && (map[k] + 2) % 4 != direction) queued = map[k];
        break;
    }
    case Echo:
        if (phase == Listen && k <= Ok) {
            if (k != cells[cursor]) end(db, score >= 5);
            else {
                echoLast = k;
                action = now + 135;
                if (++cursor == level) {
                    score = level;
                    if (level == 32) end(db, true);
                    else repeatRound();
                }
            }
        }
        break;
    case Duel:
        if (k == Ok && due(now, action)) {
            match = uint32_t(random(255) + 1);
            action = now + 750;
            next = now;
            ++level;
        }
        break;
    case Rps:
        if (phase != Locked && (k == Up || k == Down)) choice = wrap(choice + (k == Up ? -1 : 1), 3);
        if (k == Ok && phase == Run) {
            phase = Locked;
            next = now;
            started = now;
        }
        break;
    case Pet:
        if (k == Ok && db.snacks < 99 && (!db.snacks || due(now, action))) {
            ++db.snacks;
            action = now + 5000;
            updated = true;
        }
        break;
    case Tag:
        if (k == Up && !tagged) {
            tagged = true;
            tagFx = now;
        }
        if (k == Ok && tagged && due(now, action)) {
            sentTag = true;
            next = now;
            action = now + 1800;
        }
        break;
    case Glide:
        if (k == Up || k == Ok) vy = -18;
        break;
    case Bricks:
        if (k == Up || k == Down) paddle = std::clamp(paddle + (k == Up ? -9 : 9), 0, 104);
        break;
    default:
        break;
    }
    return true;
}

void Game::tick(Data& db, Platform& hw, uint32_t ms, uint32_t self) {
    now = ms;
    if (ack && due(now, ackAt)) {
        if (id == Duel) hw.beam(irWord(Ir::Hit, ack));
        if (id == Tag) hw.send({Kind::Buzz, self, ack, 0, {}});
        ack = 0;
    }
    if (id == Rps && replyTo && due(now, ackAt) && !due(now, replyUntil)) {
        hw.beam(irWord(Ir::Answer, (replyTo << 11) | (match << 2) | unsigned(choice)));
        ackAt = now + 280 + random(90);
    }
    if (id == Tag && phase != Intro && (phase != Over || now - tagFx < 53000)) {
        selfTag = self;
        rank(self, score, now);
        if (due(now, nextRank)) {
            hw.send({Kind::Rank, self, 0, uint32_t(score), {}});
            nextRank = now + 2100 + random(720);
        }
    }
    if (phase == Over || phase == Intro || !due(now, next)) return;
    switch (id) {
    case Snake:
        snake(db);
        break;
    case Echo:
        if (phase != Show) break;
        if (echoKey != -1) {
            echoKey = -1;
            next = now + 155;
            if (cursor == level) {
                phase = Listen;
                cursor = 0;
            }
        } else {
            echoKey = cells[cursor++];
            next = now + uint32_t(std::max(220, 490 - level * 12));
        }
        break;
    case Glide:
        flight(db);
        break;
    case Bricks:
        brick(db);
        break;
    case Duel:
        if (match) {
            peerId = ((self & 0xfff) << 8) | match;
            hw.beam(irWord(Ir::Shot, peerId));
            match = 0;
        }
        break;
    case Rps:
        if (phase == Locked) {
            if (now - started > 16000) {
                phase = Run;
                replyTo = 0;
                match = uint32_t(random(511) + 1);
            } else if (!replyTo) {
                hw.beam(irWord(Ir::Choice, (match << 2) | unsigned(choice)));
                next = now + 275 + random(180);
            }
        }
        break;
    case Tag:
        if (sentTag && due(now, action)) sentTag = false;
        if (sentTag) {
            hw.send({Kind::Spark, self, 0, 1, {}});
            next = now + 390;
        }
        if (tagged && now - tagFx > 45000) end(db, score > 0);
        break;
    default:
        break;
    }
}

void Game::infrared(Ir type, uint32_t value, Data& db, uint32_t ms, uint32_t self) {
    now = ms;
    if (id == Duel && phase == Run) {
        if (type == Ir::Shot && (value >> 8) != (self & 0xfff) && now - lastIncoming > 590) {
            lastIncoming = now;
            ack = value;
            ackAt = now + 100;
            if (--lives == 0) end(db, false);
        } else if (type == Ir::Hit && value == peerId && peerId && !due(now, action)) {
            ++hits;
            peerId = 0;
            score = hits;
            if (hits == 3) end(db, true);
        }
    } else if (id == Rps && phase == Locked) {
        const int move = value & 3;
        const uint32_t other = (value >> 2) & 511;
        if (move == 3 || !other) return;
        if (type == Ir::Choice || (type == Ir::Answer && value >> 11 == match)) {
            replyTo = other;
            ackAt = now + 100;
            replyUntil = now + 1550;
            decide(db, move);
        }
    }
}

void Game::spark(const Packet& packet, uint32_t self, uint32_t ms) {
    if (id != Tag || phase == Intro || packet.from == self || !packet.from) return;
    if (packet.kind == Kind::Rank && packet.value <= unsigned(countOf(scored))) {
        rank(packet.from, int(packet.value), ms);
        return;
    }
    if (phase != Run) return;
    if (packet.kind == Kind::Spark && !tagged) {
        tagged = true;
        tagFx = ms;
        ack = packet.from;
        ackAt = ms + 60 + random(200);
    }
    if (packet.kind == Kind::Buzz && packet.to == self && sentTag && score < countOf(scored)) {
        if (std::find(scored, scored + score, packet.from) == scored + score) scored[score++] = packet.from;
    }
}

void Game::rank(uint32_t who, int value, uint32_t ms) {
    Rank* slot = &ranks[0];
    for (Rank& row : ranks) {
        if (row.who == who) {
            slot = &row;
            break;
        }
        if (!row.who || ms - row.last > ms - slot->last) slot = &row;
    }
    *slot = {who, ms, value};
}

void Game::drawRanks(Screen& display) const {
    Rank sorted[16];
    int used = 0;
    for (const auto& row : ranks) {
        if (row.who && (row.who == selfTag || now - row.last < 15000)) sorted[used++] = row;
    }
    std::sort(sorted, sorted + used, [](const Rank& a, const Rank& b) {
        if (a.value != b.value) return a.value > b.value;
        return a.who < b.who;
    });
    display.header("SPARK TAG", "TOP 4");
    for (int i = 0; i < std::min(used, 4); ++i) {
        char name[24], value[12];
        snprintf(name, sizeof(name), "%d  %05lX%s", i + 1, (unsigned long)sorted[i].who,
                 sorted[i].who == selfTag ? " (me)" : "");
        snprintf(value, sizeof(value), "%d", sorted[i].value);
        display.row(i, name, sorted[i].who == selfTag, value);
    }
    display.footer("DOWN : return");
}

void Game::drawPlay(Screen& s, const Data& db) const {
    char t[28];
    snprintf(t, sizeof(t), "%d", score);
    switch (id) {
    case Snake:
        s.header("SNAKE", t);
        s.border(15, 13, 98, 50);
        for (int i = 0; i < length; ++i) {
            s.box(16 + (cells[i] % 24) * 4, 14 + (cells[i] / 24) * 4, i ? 3 : 4, i ? 3 : 4);
        }
        s.border(16 + (fruit % 24) * 4, 14 + (fruit / 24) * 4, 3, 3);
        break;
    case Echo: {
        snprintf(t, sizeof(t), "#%d", level);
        s.header(phase == Show ? "WATCH" : "YOUR TURN", t);
        const int key = phase == Show ? echoKey : (due(now, action) ? -1 : echoLast);
        const int xx[] = {50, 50, 12, 88}, yy[] = {14, 40, 27, 27};
        for (int i = 0; i < 4; ++i) {
            if (key == i) s.box(xx[i], yy[i], 28, 11);
            else s.border(xx[i], yy[i], 28, 11);
            s.text(xx[i] + (i == Down || i == Back ? 2 : 8), yy[i] + 2, directions[i], 1, key != i);
        }
        s.progress(11, 56, 106, cursor, level);
        break;
    }
    case Glide: {
        s.header("CLOUD CUB", t);
        s.box(x, 12, 8, gap - 24);
        s.box(x, gap + 12, 8, 52 - gap);
        const int py = y / 8;
        s.box(20, py - 2, 6, 5);
        s.dot(24, py - 1, false);
        s.box(26, py, 2, 1);
        s.line(20, py, 17, py + (vy > 0 ? -2 : 2));
        break;
    }
    case Bricks:
        snprintf(t, sizeof(t), "%d/%d", lives, score);
        s.header("BALLS / SCORE", t);
        for (int i = 0; i < 36; ++i) {
            if (cells[i]) s.box(4 + (i % 12) * 10, 15 + (i / 12) * 5, 9, 4);
        }
        s.box(x, y, 2, 2);
        s.box(paddle, 59, 24, 3);
        break;
    case Duel:
        s.header("IR DUEL", teams[db.me.team]);
        for (int i = 0; i < 3; ++i) {
            if (lives > i) s.box(12 + i * 36, 16, 32, 6);
            else s.border(12 + i * 36, 16, 32, 6);
        }
        snprintf(t, sizeof(t), "%d HITS", hits);
        s.center(30, t, 2);
        s.footer(now - lastIncoming < 550 ? "OUCH!" : due(now, action) ? "OK : fire" : "Recharging");
        break;
    case Rps:
        s.header("ROCK PAPER CLAW");
        s.center(17, phase == Locked ? "CHOICE LOCKED" : "UP / DOWN to pick");
        s.center(32, phase == Locked ? "..." : moves[choice], 2);
        s.footer(phase == Locked ? "Aim at other badge" : "OK : lock & send");
        break;
    case Pet: {
        int xp = db.xp();
        int rank = std::min(9, xp / 25 + 1);
        snprintf(t, sizeof(t), "LV %d", rank);
        s.header("SENTINEL", t);
        s.image(6, 17 + int(now / 510 % 2) * 2, miniLion, 36, 30);
        s.text(52, 16, rank >= 7 ? "Guardian" : rank >= 3 ? "Ranger" : "Cub");
        snprintf(t, sizeof(t), "%d XP", xp);
        s.text(52, 29, t);
        s.progress(52, 42, 68, rank >= 9 ? 25 : xp % 25, 25);
        s.footer(db.snacks >= 99 || !due(now, action) ? "Happy paws!" : "OK treat / BACK out");
        break;
    }
    case Tag:
        s.header("TAG: DN ranks", t);
        s.center(19, tagged ? "LIT!" : "WAITING", 2);
        if (tagged) {
            s.progress(8, 41, 112, 45000 - int(now - tagFx), 45000);
            s.footer(sentTag ? "Passing spark..." : "OK : pass spark");
        } else {
            s.center(39, "Get a spark nearby");
            s.footer("UP : start spark");
        }
        break;
    default:
        break;
    }
}

void Game::draw(Screen& s, const Data& db) const {
    if (id == Tag && showRanks) {
        drawRanks(s);
        return;
    }
    char t[32];
    if (phase == Intro) {
        snprintf(t, sizeof(t), "%u", unsigned(db.best[id]));
        s.header(games[id], t);
        for (int i = 0; i < 3; ++i) s.center(16 + i * 12, prompts[id][i]);
        s.footer("OK play / BACK quit");
    } else if (phase == Over) {
        s.header(games[id]);
        s.center(16, win ? "YOU WIN" : id == Rps && opponent == choice ? "DRAW" : "GAME OVER", 2);
        if (id == Rps && opponent >= 0) snprintf(t, sizeof(t), "%s vs %s", moves[choice], moves[opponent]);
        else snprintf(t, sizeof(t), "Score %d  Best %u", score, unsigned(db.best[id]));
        s.center(39, t);
        s.footer("OK again / BACK out");
    } else {
        drawPlay(s, db);
    }
}

void Game::lights(uint32_t* leds, const Data& db) const {
    if (phase == Over) {
        for (int i = 0; i < 3; ++i) leds[i] = win ? 0x10ff40 : 0xff2000;
    } else if (id == Echo) {
        int key = phase == Show ? echoKey : (due(now, action) ? -1 : echoLast);
        if (key >= 0 && key < 4) leds[key % 3] = colours[key];
    } else if (id == Duel) {
        for (int i = 0; i < lives; ++i) leds[i] = now - lastIncoming < 300 ? 0xff0000 : colours[db.me.team];
    } else if (id == Tag && tagged) {
        leds[now / 120 % 3] = 0xff5500;
    } else leds[1] = colours[db.me.team];
}
}  // namespace sent
