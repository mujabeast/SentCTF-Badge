#pragma once
#include "core/types.h"
#include "core/screen.h"

namespace sent {
enum GameId : uint8_t { Snake, Echo, Duel, Rps, Pet, Tag, Glide, Bricks, GamesTotal };
constexpr const char* games[] = {
    "Snake", "Echo Paws", "IR Duel", "Rock Paper Claw", "Pocket Sentinel", "Spark Tag", "Cloud Cub", "Brick Patrol"
};

class Game {
    enum Phase { Intro, Run, Over, Show, Listen, Locked, Paused };
    Phase phase = Intro;
    GameId id = Snake;
    uint32_t now = 0, rng = 42, next = 0, action = 0, started = 0, peerId = 0;
    uint32_t lastIncoming = 0, ack = 0, ackAt = 0, tagFx = 0;
    uint16_t cells[24 * 12]{};
    int direction = 0, queued = 0, length = 4, fruit = 0;
    int x = 0, y = 0, vx = 0, vy = 0, gap = 0, paddle = 0;
    int level = 0, cursor = 0, score = 0, lives = 3, hits = 0;
    int opponent = -1, choice = 0, echoKey = -1, echoLast = -1;
    uint32_t match = 0, replyTo = 0, replyUntil = 0;
    bool win = false, tagged = false, sentTag = false, showRanks = false;
    struct Rank { uint32_t who = 0, last = 0; int value = 0; } ranks[16];
    uint32_t nextRank = 0, selfTag = 0, scored[48]{};
    void rank(uint32_t who, int value, uint32_t ms);
    void drawRanks(Screen& display) const;
    int random(int bound);
    void play(Data& db);
    void end(Data& db, bool victory);
    void apple();
    void snake(Data& db);
    void flight(Data& db);
    void brick(Data& db);
    void repeatRound();
    void drawPlay(Screen& s, const Data& db) const;
    void decide(Data& db, int other);
public:
    bool updated = false;
    void begin(GameId game, uint32_t ms, uint32_t seed);
    bool input(Key button, Data& db, uint32_t ms);
    void tick(Data& db, Platform& hw, uint32_t ms, uint32_t self);
    void infrared(Ir type, uint32_t value, Data& db, uint32_t ms, uint32_t self);
    void spark(const Packet& packet, uint32_t self, uint32_t ms);
    void draw(Screen& s, const Data& db) const;
    void lights(uint32_t* pixels, const Data& db) const;
    bool running() const { return phase != Intro && phase != Over && phase != Paused; }
    bool repeatInput() const { return id == Bricks; }
    int points() const { return score; }
    bool caught() const { return tagged; }
    bool ended() const { return phase == Over; }
    bool won() const { return win; }
    GameId which() const { return id; }
};
}  // namespace sent
