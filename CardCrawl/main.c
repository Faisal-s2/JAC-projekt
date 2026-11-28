#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SAVE_FILE "save.dat"
#define HAND_SIZE 4
#define BASE_HP 12
#define MAX_UPGRADE_LEVEL 5
#define BASE_CRIT 10
#define DODGE_CHANCE 8
#define POISON_DMG 2
#define MAX_COMBO 3
#define BAR_WIDTH 20

static int useColor = 1;

static const char *col(const char *code) { return useColor ? code : ""; }

#define RESET   col("\033[0m")
#define BOLD    col("\033[1m")
#define RED     col("\033[31m")
#define GREEN   col("\033[32m")
#define YELLOW  col("\033[33m")
#define BLUE    col("\033[34m")
#define MAGENTA col("\033[35m")
#define CYAN    col("\033[36m")

typedef enum { SWORD, SHIELD, POTION, SPECIAL, POISON, BASH, CARD_COUNT } CardType;

const char *cardNames[] = {"Sword", "Shield", "Potion", "Special", "Poison", "Bash"};

typedef enum { INTENT_ATTACK, INTENT_HEAVY, INTENT_GUARD } Intent;

typedef struct {
    int hp;
    int maxHp;
    int shield;
    int xp;
    int coins;
    int swordDmg;
    int potionHeal;
    int critChance;
    int combo;
    int kills;
} Player;

typedef struct {
    int totalXp;
    int coins;
    int bestXp;
    int bestCoins;
    int gamesPlayed;
    int upHp;
    int upSword;
    int upPotion;
    int upShield;
    int upCrit;
    int bestRoom;
} Progress;

typedef struct {
    const char *name;
    int minHp, maxHp;
    int minAtk, maxAtk;
    int xp;
    int minCoins, maxCoins;
    int minRoom;
} MonsterType;

typedef struct {
    const MonsterType *type;
    char name[40];
    int hp;
    int maxHp;
    int atk;
    int poison;
    int stunned;
    int isBoss;
    Intent intent;
} Monster;

const MonsterType monsterTypes[] = {

    {"Slime",    5,  7,  1, 2,   5,  2,  4, 1},
    {"Goblin",   6,  9,  2, 3,   8,  3,  6, 1},
    {"Skeleton", 8, 12,  2, 4,  12,  5,  8, 3},
    {"Orc",     12, 16,  3, 5,  15,  7, 11, 5},
    {"Dragon",  18, 24,  5, 7,  30, 15, 25, 8}
};
const int monsterTypeCount = sizeof(monsterTypes) / sizeof(monsterTypes[0]);

void clearInput(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

int readInt(void) {
    char buf[64];
    if (!fgets(buf, sizeof buf, stdin)) {
        printf("\nInput closed. Bye!\n");
        exit(0);
    }
    if (!strchr(buf, '\n')) clearInput();

    char *end;
    long v = strtol(buf, &end, 10);
    if (end == buf) return -1;
    while (*end == ' ' || *end == '\t') end++;
    if (*end != '\n' && *end != '\0') return -1;
    return (int) v;
}

void waitEnter(void) {
    char buf[64];
    printf("%s(press Enter to continue)%s", CYAN, RESET);
    if (!fgets(buf, sizeof buf, stdin)) exit(0);
    if (!strchr(buf, '\n')) clearInput();
}

void printLine(void) {
    printf("%s------------------------------------------------%s\n", BLUE, RESET);
}

void printBar(int cur, int max, int width, const char *color) {
    if (cur < 0) cur = 0;
    int filled = max > 0 ? cur * width / max : 0;
    if (cur > 0 && filled == 0) filled = 1;
    printf("%s[", color);
    for (int i = 0; i < width; i++) putchar(i < filled ? '#' : '-');
    printf("]%s %d/%d", RESET, cur, max);
}

const char *rankTitle(int totalXp) {
    if (totalXp < 50) return "Rookie";
    if (totalXp < 200) return "Adventurer";
    if (totalXp < 500) return "Veteran";
    if (totalXp < 1000) return "Hero";
    return "Legend";
}

void loadProgress(Progress *p) {
    memset(p, 0, sizeof *p);
    FILE *f = fopen(SAVE_FILE, "r");
    if (f == NULL) return;
    fscanf(f, "%d %d %d %d %d %d %d %d %d %d %d",
           &p->totalXp, &p->coins, &p->bestXp, &p->bestCoins, &p->gamesPlayed,
           &p->upHp, &p->upSword, &p->upPotion, &p->upShield,
           &p->upCrit, &p->bestRoom);
    fclose(f);
}

void saveProgress(const Progress *p) {
    FILE *f = fopen(SAVE_FILE, "w");
    if (f == NULL) {
        printf("%sCould not save progress!%s\n", RED, RESET);
        return;
    }
    fprintf(f, "%d %d %d %d %d %d %d %d %d %d %d\n",
            p->totalXp, p->coins, p->bestXp, p->bestCoins, p->gamesPlayed,
            p->upHp, p->upSword, p->upPotion, p->upShield,
            p->upCrit, p->bestRoom);
    fclose(f);
}

int upgradePrice(int base, int level) {
    return base * (level + 1);
}

void printShopLine(int num, const char *name, int base, int level) {
    if (level >= MAX_UPGRADE_LEVEL)
        printf("  %d) %-22s Lv %d/%d  %s[MAX]%s\n", num, name, level, MAX_UPGRADE_LEVEL, GREEN, RESET);
    else
        printf("  %d) %-22s Lv %d/%d  Price: %s%d coins%s\n",
               num, name, level, MAX_UPGRADE_LEVEL, YELLOW, upgradePrice(base, level), RESET);
}

int buyUpgrade(Progress *p, int *level, int base, const char *name) {
    if (*level >= MAX_UPGRADE_LEVEL) {
        printf("%s is already at max level!\n", name);
        return 0;
    }
    int price = upgradePrice(base, *level);
    if (p->coins < price) {
        printf("%sNot enough coins!%s You need %d, you have %d.\n", RED, RESET, price, p->coins);
        return 0;
    }
    p->coins -= price;
    (*level)++;
    printf("%sBought %s!%s Now level %d. Coins left: %d\n", GREEN, name, RESET, *level, p->coins);
    return 1;
}

void openShop(Progress *p) {
    int option;
    do {
        printf("\n%s===== SHOP =====%s  (Your coins: %s%d%s)\n", BOLD, RESET, YELLOW, p->coins, RESET);
        printShopLine(1, "Max HP +1", 15, p->upHp);
        printShopLine(2, "Sword damage +1", 20, p->upSword);
        printShopLine(3, "Potion healing +1", 20, p->upPotion);
        printShopLine(4, "Starting shield +1", 25, p->upShield);
        printShopLine(5, "Crit chance +5%", 30, p->upCrit);
        printf("  0) Back\n> ");

        option = readInt();
        int bought = 0;
        switch (option) {
            case 1: bought = buyUpgrade(p, &p->upHp, 15, "Max HP"); break;
            case 2: bought = buyUpgrade(p, &p->upSword, 20, "Sword damage"); break;
            case 3: bought = buyUpgrade(p, &p->upPotion, 20, "Potion healing"); break;
            case 4: bought = buyUpgrade(p, &p->upShield, 25, "Starting shield"); break;
            case 5: bought = buyUpgrade(p, &p->upCrit, 30, "Crit chance"); break;
            case 0: break;
            default: printf("Invalid option!\n");
        }
        if (bought) saveProgress(p);
    } while (option != 0);
}

void rollIntent(Monster *m) {
    int r = rand() % 100;
    if (r < 55) m->intent = INTENT_ATTACK;
    else if (r < 80) m->intent = INTENT_HEAVY;
    else m->intent = INTENT_GUARD;
}

Monster spawnMonster(int room) {
    int available[sizeof(monsterTypes) / sizeof(monsterTypes[0])];
    int count = 0;
    for (int i = 0; i < monsterTypeCount; i++)
        if (monsterTypes[i].minRoom <= room)
            available[count++] = i;

    Monster m;
    memset(&m, 0, sizeof m);
    m.isBoss = (room % 5 == 0);

    int idx = m.isBoss ? available[count - 1] : available[rand() % count];
    const MonsterType *t = &monsterTypes[idx];
    m.type = t;

    m.hp = t->minHp + rand() % (t->maxHp - t->minHp + 1) + room / 3;
    m.atk = t->minAtk + rand() % (t->maxAtk - t->minAtk + 1) + room / 6;
    if (m.isBoss) {
        m.hp = m.hp * 3 / 2;
        m.atk += 1;
        snprintf(m.name, sizeof m.name, "BOSS %s", t->name);
    } else {
        snprintf(m.name, sizeof m.name, "%s", t->name);
    }
    m.maxHp = m.hp;
    rollIntent(&m);
    return m;
}

void printIntent(const Monster *m) {
    printf("  Next move: ");
    if (m->stunned) {
        printf("%sSTUNNED (skips its turn)%s\n", CYAN, RESET);
        return;
    }
    switch (m->intent) {
        case INTENT_ATTACK:
            printf("%sAttack%s for %d damage\n", RED, RESET, m->atk);
            break;
        case INTENT_HEAVY:
            printf("%sHEAVY ATTACK%s for %d damage!\n", RED, RESET, m->atk * 2);
            break;
        case INTENT_GUARD:
            printf("%sRecover%s (heals 3 HP)\n", GREEN, RESET);
            break;
    }
}

CardType drawCard(void) {
    static const CardType deck[] = {
        SWORD, SWORD, SWORD, SHIELD, SHIELD, POTION, POTION, SPECIAL, POISON, BASH
    };
    return deck[rand() % (int) (sizeof deck / sizeof deck[0])];
}

void drawHand(CardType hand[], int used[]) {
    for (int i = 0; i < HAND_SIZE; i++) {
        hand[i] = drawCard();
        used[i] = 0;
    }
}

void showHand(const CardType hand[], const int used[], const Player *pl) {
    printf("\n%sYour hand:%s\n", BOLD, RESET);
    for (int i = 0; i < HAND_SIZE; i++) {
        if (used[i]) {
            printf("  [%d] %s--used--%s\n", i + 1, CYAN, RESET);
            continue;
        }
        switch (hand[i]) {
            case SWORD:
                printf("  [%d] %sSword%s   - deal %d damage (combo & crit possible)\n",
                       i + 1, RED, RESET, pl->swordDmg);
                break;
            case SHIELD:
                printf("  [%d] %sShield%s  - block 3 damage\n", i + 1, BLUE, RESET);
                break;
            case POTION:
                printf("  [%d] %sPotion%s  - heal %d HP\n", i + 1, GREEN, RESET, pl->potionHeal);
                break;
            case SPECIAL:
                printf("  [%d] %sSpecial%s - random powerful effect\n", i + 1, MAGENTA, RESET);
                break;
            case POISON:
                printf("  [%d] %sPoison%s  - %d dmg/turn for 3 turns\n", i + 1, GREEN, RESET, POISON_DMG);
                break;
            case BASH:
                printf("  [%d] %sBash%s    - 2 damage + stun the monster\n", i + 1, YELLOW, RESET);
                break;
            default: break;
        }
    }
    printf("  [0] Redraw hand (monster gets a free turn)\n");
}

void hitMonster(Monster *m, int dmg) {
    m->hp -= dmg;
    if (m->hp < 0) m->hp = 0;
}

void useCard(CardType card, Player *pl, Monster *m) {
    if (card != SWORD) pl->combo = 0;

    switch (card) {
        case SWORD: {
            int dmg = pl->swordDmg + pl->combo;
            if (pl->combo > 0)
                printf("%sCombo x%d!%s (+%d damage)\n", YELLOW, pl->combo + 1, RESET, pl->combo);
            if (pl->combo < MAX_COMBO) pl->combo++;
            if (rand() % 100 < pl->critChance) {
                dmg *= 2;
                printf("%s*** CRITICAL HIT! ***%s\n", RED, RESET);
            }
            printf("You slash the %s for %s%d%s damage!\n", m->name, RED, dmg, RESET);
            hitMonster(m, dmg);
            break;
        }
        case SHIELD:
            pl->shield += 3;
            printf("You raise your shield (+3 block). Shield: %d\n", pl->shield);
            break;
        case POTION:
            pl->hp += pl->potionHeal;
            if (pl->hp > pl->maxHp) pl->hp = pl->maxHp;
            printf("You drink a potion and heal %d HP. HP = %d\n", pl->potionHeal, pl->hp);
            break;
        case POISON:
            m->poison += 3;
            printf("You coat the %s in poison! (%d turns)\n", m->name, m->poison);
            break;
        case BASH:
            printf("You bash the %s for 2 damage and stun it!\n", m->name);
            hitMonster(m, 2);
            m->stunned = 1;
            break;
        case SPECIAL: {
            int roll = rand() % 4;
            if (roll == 0) {
                printf("%sSpecial: Fireball!%s 6 damage!\n", MAGENTA, RESET);
                hitMonster(m, 6);
            } else if (roll == 1) {
                int heal = pl->maxHp / 2;
                pl->hp += heal;
                if (pl->hp > pl->maxHp) pl->hp = pl->maxHp;
                printf("%sSpecial: Healing light!%s +%d HP\n", MAGENTA, RESET, heal);
            } else {
                printf("%sSpecial: Lightning!%s 4 damage and the monster is stunned!\n", MAGENTA, RESET);
                hitMonster(m, 4);
                m->stunned = 1;
            }
            break;
        }
        default: break;
    }
}

void damagePlayer(Player *pl, const Monster *m, int dmg) {
    if (rand() % 100 < DODGE_CHANCE) {
        printf("%sYou dodge the %s's attack!%s\n", CYAN, m->name, RESET);
        return;
    }
    int blocked = (pl->shield >= dmg) ? dmg : pl->shield;
    pl->shield -= blocked;
    dmg -= blocked;
    pl->hp -= dmg;
    if (pl->hp < 0) pl->hp = 0;
    printf("The %s hits you for %s%d%s damage", m->name, RED, dmg, RESET);
    if (blocked > 0) printf(" (%s%d blocked%s)", BLUE, blocked, RESET);
    printf(". HP: %d/%d\n", pl->hp, pl->maxHp);
}

void monsterTurn(Monster *m, Player *pl) {
    if (m->poison > 0) {
        printf("%sPoison burns the %s for %d damage!%s\n", GREEN, m->name, POISON_DMG, RESET);
        hitMonster(m, POISON_DMG);
        m->poison--;
        if (m->hp <= 0) return;
    }
    if (m->stunned) {
        printf("The %s is stunned and cannot act!\n", m->name);
        m->stunned = 0;
        rollIntent(m);
        return;
    }
    switch (m->intent) {
        case INTENT_ATTACK:
            damagePlayer(pl, m, m->atk);
            break;
        case INTENT_HEAVY:
            printf("%sThe %s unleashes a heavy attack!%s\n", RED, m->name, RESET);
            damagePlayer(pl, m, m->atk * 2);
            break;
        case INTENT_GUARD:
            m->hp += 3;
            if (m->hp > m->maxHp) m->hp = m->maxHp;
            printf("The %s recovers 3 HP.\n", m->name);
            break;
    }
    rollIntent(m);
}

void showStatus(const Player *pl, const Monster *m) {
    printLine();
    printf(" %sYOU%s     ", BOLD, RESET);
    printBar(pl->hp, pl->maxHp, BAR_WIDTH, GREEN);
    printf("  Shield: %s%d%s\n", BLUE, pl->shield, RESET);
    printf(" %s%s%s ", m->isBoss ? RED : BOLD, m->name, RESET);
    printBar(m->hp, m->maxHp, BAR_WIDTH, RED);
    if (m->poison > 0) printf("  %s[poisoned x%d]%s", GREEN, m->poison, RESET);
    printf("\n");
    printIntent(m);
    printLine();
}

void playGame(Progress *prog) {
    Player pl;
    memset(&pl, 0, sizeof pl);
    pl.maxHp = BASE_HP + prog->upHp;
    pl.hp = pl.maxHp;
    pl.swordDmg = 3 + prog->upSword;
    pl.potionHeal = 3 + prog->upPotion;
    pl.critChance = BASE_CRIT + 5 * prog->upCrit;

    int room = 1;

    printf("\n%s=== Game started! ===%s\n", BOLD, RESET);
    printf("HP %d | Sword %d | Potion %d | Crit %d%%\n",
           pl.maxHp, pl.swordDmg, pl.potionHeal, pl.critChance);

    while (pl.hp > 0) {
        Monster m = spawnMonster(room);
        pl.shield = prog->upShield;
        pl.combo = 0;

        printf("\n%s########  ROOM %d  ########%s\n", YELLOW, room, RESET);
        if (m.isBoss) printf("%s!!! A BOSS blocks your path !!!%s\n", RED, RESET);
        printf("A %s%s%s appears!\n", RED, m.name, RESET);
        if (pl.shield > 0) printf("(Starting shield: %d)\n", pl.shield);

        CardType hand[HAND_SIZE];
        int used[HAND_SIZE];
        drawHand(hand, used);
        int cardsLeft = HAND_SIZE;

        while (pl.hp > 0 && m.hp > 0) {
            showStatus(&pl, &m);
            showHand(hand, used, &pl);

            printf("Choose a card (1-%d, 0 = redraw): ", HAND_SIZE);
            int choice = readInt();
            if (choice < 0 || choice > HAND_SIZE || (choice > 0 && used[choice - 1])) {
                printf("%sInvalid choice!%s\n", RED, RESET);
                continue;
            }

            printf("\n");
            if (choice == 0) {
                printf("You shuffle a fresh hand, leaving yourself open...\n");
                pl.combo = 0;
                drawHand(hand, used);
                cardsLeft = HAND_SIZE;
            } else {
                int i = choice - 1;
                used[i] = 1;
                cardsLeft--;
                useCard(hand[i], &pl, &m);
                if (m.hp <= 0) break;
            }

            monsterTurn(&m, &pl);
            if (m.hp <= 0 || pl.hp <= 0) break;

            if (cardsLeft == 0) {
                printf("\n%sYou draw a new hand.%s\n", CYAN, RESET);
                drawHand(hand, used);
                cardsLeft = HAND_SIZE;
            }
        }

        if (pl.hp <= 0) {
            printf("\n%sYou were slain by the %s...%s\n", RED, m.name, RESET);
            break;
        }

        int mult = m.isBoss ? 2 : 1;
        int gainedXp = m.type->xp * mult;
        int gainedCoins = (m.type->minCoins +
                           rand() % (m.type->maxCoins - m.type->minCoins + 1)) * mult;
        pl.xp += gainedXp;
        pl.coins += gainedCoins;
        pl.kills++;
        printf("\n%s*** %s defeated! ***%s  +%d XP, +%d coins\n",
               GREEN, m.name, RESET, gainedXp, gainedCoins);

        if (rand() % 100 < 20) {
            int bonus = 3 + rand() % 4;
            pl.coins += bonus;
            printf("%sYou find a treasure chest! +%d coins%s\n", YELLOW, bonus, RESET);
        }

        int heal = m.isBoss ? pl.maxHp / 2 : 2;
        int before = pl.hp;
        pl.hp += heal;
        if (pl.hp > pl.maxHp) pl.hp = pl.maxHp;
        if (pl.hp > before)
            printf("You catch your breath and recover %d HP. (%d/%d)\n", pl.hp - before, pl.hp, pl.maxHp);

        printf("Run so far: %d XP, %d coins, %d kills\n", pl.xp, pl.coins, pl.kills);
        room++;
        waitEnter();
    }

    printf("\n%s=== GAME OVER === (reached room %d)%s\n", RED, room, RESET);
    printf("This run: %d XP, %d coins, %d kills\n", pl.xp, pl.coins, pl.kills);

    if (pl.xp > prog->bestXp) printf("%sNew best XP record!%s\n", YELLOW, RESET);
    if (room > prog->bestRoom) printf("%sNew deepest room record!%s\n", YELLOW, RESET);

    prog->totalXp += pl.xp;
    prog->coins += pl.coins;
    if (pl.xp > prog->bestXp) prog->bestXp = pl.xp;
    if (pl.coins > prog->bestCoins) prog->bestCoins = pl.coins;
    if (room > prog->bestRoom) prog->bestRoom = room;
    prog->gamesPlayed++;
    saveProgress(prog);
    printf("Progress saved! Visit the shop to spend your coins.\n");
}


void showStats(const Progress *p) {
    printf("\n%s=== Your Stats ===%s\n", BOLD, RESET);
    printf("Rank          : %s%s%s\n", YELLOW, rankTitle(p->totalXp), RESET);
    printf("Games played  : %d\n", p->gamesPlayed);
    printf("Total XP      : %d\n", p->totalXp);
    printf("Coins (wallet): %d\n", p->coins);
    printf("Best XP run   : %d\n", p->bestXp);
    printf("Best coins    : %d\n", p->bestCoins);
    printf("Deepest room  : %d\n", p->bestRoom);
    printf("Upgrades      : HP Lv%d, Sword Lv%d, Potion Lv%d, Shield Lv%d, Crit Lv%d\n",
           p->upHp, p->upSword, p->upPotion, p->upShield, p->upCrit);
}

void showHelp(void) {
    printf("\n%s=== How to play ===%s\n", BOLD, RESET);
    printf("- Each room has a monster. Each turn you play ONE card, then it acts.\n");
    printf("- The monster shows its next move: Attack, HEAVY attack (x2), or Recover.\n");
    printf("  Plan around it: use Shield before a heavy hit, Bash to stun it.\n");
    printf("- Chain Swords for combo bonus damage (up to +%d). Swords can crit.\n", MAX_COMBO);
    printf("- Poison deals %d damage to the monster every turn for 3 turns.\n", POISON_DMG);
    printf("- You have a %d%% chance to dodge any attack.\n", DODGE_CHANCE);
    printf("- When your hand runs out you draw a new one. [0] redraws early,\n");
    printf("  but the monster gets a free turn.\n");
    printf("- Every 5th room is a BOSS: tougher, but it pays double and heals you.\n");
    printf("- Coins are kept after you die. Spend them in the shop on upgrades.\n");
}

int main(void) {
    srand((unsigned) time(NULL));
    if (getenv("NO_COLOR") != NULL) useColor = 0;

    Progress prog;
    loadProgress(&prog);

    int option;
    do {
        printf("\n%s==== CARD CRAWL ====%s  (%s%s%s)\n",
               BOLD, RESET, YELLOW, rankTitle(prog.totalXp), RESET);
        printf("Coins: %s%d%s\n", YELLOW, prog.coins, RESET);
        printf("1) Play\n2) Shop\n3) Stats\n4) How to play\n5) Toggle colors (%s)\n"
               "6) Reset progress\n0) Exit\n> ", useColor ? "on" : "off");
        option = readInt();

        switch (option) {
            case 1: playGame(&prog); break;
            case 2: openShop(&prog); break;
            case 3: showStats(&prog); break;
            case 4: showHelp(); break;
            case 5:
                useColor = !useColor;
                printf("Colors %s.\n", useColor ? "enabled" : "disabled");
                break;
            case 6:
                printf("This erases ALL progress. Type 1 to confirm: ");
                if (readInt() == 1) {
                    remove(SAVE_FILE);
                    loadProgress(&prog);
                    printf("Progress reset.\n");
                } else {
                    printf("Cancelled.\n");
                }
                break;
            case 0: break;
            default: printf("Invalid option!\n");
        }
    } while (option != 0);

    printf("Thanks for playing!\n");
    return 0;
}