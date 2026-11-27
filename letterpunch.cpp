// LetterPunch V1 "Pocker" - UCI chess engine
// Bitboards (hyperbola quintessence), PVS alpha-beta, TT, Lazy SMP, tapered eval.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
using namespace std;

typedef uint64_t U64;
typedef uint16_t Move;
#define ENGINE_NAME "LetterPunch V1 Pocker"

enum { WHITE, BLACK };
enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };
enum { EMPTY = 12 };
enum { F_QUIET = 0, F_DOUBLE = 1, F_KCASTLE = 2, F_QCASTLE = 3, F_CAPTURE = 4, F_EP = 5, F_PROMO = 8 };
enum { TT_LOWER = 1, TT_UPPER = 2, TT_EXACT = 3 };

const int INF = 32000, MATE = 31000, MAXPLY = 128, MATE_BOUND = MATE - MAXPLY, NOEVAL = -32001;
const U64 FILE_A = 0x0101010101010101ULL, FILE_H = 0x8080808080808080ULL;

static inline int popcnt(U64 b) { return __builtin_popcountll(b); }
static inline int lsb(U64 b) { return __builtin_ctzll(b); }
static inline int poplsb(U64 &b) { int s = lsb(b); b &= b - 1; return s; }
static inline U64 bit(int s) { return 1ULL << s; }
static inline int mfrom(Move m) { return m & 63; }
static inline int mto(Move m) { return (m >> 6) & 63; }
static inline int mflag(Move m) { return m >> 12; }
static inline Move mk(int f, int t, int fl) { return (Move)(f | (t << 6) | (fl << 12)); }

// ------------------------------------------------------------------ tables
static U64 knightAtt[64], kingAtt[64], pawnAtt[2][64], fileEx[64], diagEx[64], antiEx[64];
static U64 passedMask[2][64], fileBB[8], adjFiles[8];
static uint8_t rankAttT[8][256];
static U64 Zpc[12][64], Zep[8], Zcas[16], Zside;
static int castleMask[64];
static int pstMg[12][64], pstEg[12][64];
static int LMR[64][64];
static const int PH[6] = {0, 1, 1, 2, 4, 0};
static const int SEEV[6] = {100, 320, 330, 500, 900, 20000};

static const int MGV[6] = {82, 337, 365, 477, 1025, 0}, EGV[6] = {94, 281, 297, 512, 936, 0};
static const int MGT[6][64] = {
{0,0,0,0,0,0,0,0, 98,134,61,95,68,126,34,-11, -6,7,26,31,65,56,25,-20, -14,13,6,21,23,12,17,-23,
 -27,-2,-5,12,17,6,10,-25, -26,-4,-4,-10,3,3,33,-12, -35,-1,-20,-23,-15,24,38,-22, 0,0,0,0,0,0,0,0},
{-167,-89,-34,-49,61,-97,-15,-107, -73,-41,72,36,23,62,7,-17, -47,60,37,65,84,129,73,44, -9,17,19,53,37,69,18,22,
 -13,4,16,13,28,19,21,-8, -23,-9,12,10,19,17,25,-16, -29,-53,-12,-3,-1,18,-14,-19, -105,-21,-58,-33,-17,-28,-19,-23},
{-29,4,-82,-37,-25,-42,7,-8, -26,16,-18,-13,30,59,18,-47, -16,37,43,40,35,50,37,-2, -4,5,19,50,37,37,7,-2,
 -6,13,13,26,34,12,10,4, 0,15,15,15,14,27,18,10, 4,15,16,0,7,21,33,1, -33,-3,-14,-21,-13,-12,-39,-21},
{32,42,32,51,63,9,31,43, 27,32,58,62,80,67,26,44, -5,19,26,36,17,45,61,16, -24,-11,7,26,24,35,-8,-20,
 -36,-26,-12,-1,9,-7,6,-23, -45,-25,-16,-17,3,0,-5,-33, -44,-16,-20,-9,-1,11,-6,-71, -19,-13,1,17,16,7,-37,-26},
{-28,0,29,12,59,44,43,45, -24,-39,-5,1,-16,57,28,54, -13,-17,7,8,29,56,47,57, -27,-27,-16,-16,-1,17,-2,1,
 -9,-26,-9,-10,-2,-4,3,-3, -14,2,-11,-2,-5,2,14,5, -35,-8,11,2,8,15,-3,1, -1,-18,-9,10,-15,-25,-31,-50},
{-65,23,16,-15,-56,-34,2,13, 29,-1,-20,-7,-8,-4,-38,-29, -9,24,2,-16,-20,6,22,-22, -17,-20,-12,-27,-30,-25,-14,-36,
 -49,-1,-27,-39,-46,-44,-33,-51, -14,-14,-22,-46,-44,-30,-15,-27, 1,7,-8,-64,-43,-16,9,8, -15,36,12,-54,8,-28,24,14}};
static const int EGT[6][64] = {
{0,0,0,0,0,0,0,0, 178,173,158,134,147,132,165,187, 94,100,85,67,56,53,82,84, 32,24,13,5,-2,4,17,17,
 13,9,-3,-7,-7,-8,3,-1, 4,7,-6,1,0,-5,-1,-8, 13,8,8,10,13,0,2,-7, 0,0,0,0,0,0,0,0},
{-58,-38,-13,-28,-31,-27,-63,-99, -25,-8,-25,-2,-9,-25,-24,-52, -24,-20,10,9,-1,-9,-19,-41, -17,3,22,22,22,11,8,-18,
 -18,-6,16,25,16,17,4,-18, -23,-3,-1,15,10,-3,-20,-22, -42,-20,-10,-5,-2,-20,-23,-44, -29,-51,-23,-15,-22,-18,-50,-64},
{-14,-21,-11,-8,-7,-9,-17,-24, -8,-4,7,-12,-3,-13,-4,-14, 2,-8,0,-1,-2,6,0,4, -3,9,12,9,14,10,3,2,
 -6,3,13,19,7,10,-3,-9, -12,-3,8,10,13,3,-7,-15, -14,-18,-7,-1,4,-9,-15,-27, -23,-9,-23,-5,-9,-16,-5,-17},
{13,10,18,15,12,12,8,5, 11,13,13,11,-3,3,8,3, 7,7,7,5,4,-3,-5,-3, 4,3,13,1,2,1,-1,2,
 3,5,8,4,-5,-6,-8,-11, -4,0,-5,-1,-7,-12,-8,-16, -6,-6,0,2,-9,-9,-11,-3, -9,2,3,-1,-5,-13,4,-20},
{-9,22,22,27,27,19,10,20, -17,20,32,41,58,25,30,0, -20,6,9,49,47,35,19,9, 3,22,24,45,57,40,57,36,
 -18,28,19,47,31,34,39,23, -16,-27,15,6,9,17,10,5, -22,-23,-30,-16,-16,-23,-36,-32, -33,-28,-22,-43,-5,-32,-20,-41},
{-74,-35,-18,-18,-11,15,4,-17, -12,17,14,17,17,38,23,11, 10,17,23,15,20,45,44,13, -8,22,24,27,26,33,26,3,
 -18,-4,21,24,27,23,9,-11, -19,-3,11,21,23,16,7,-9, -27,-11,4,13,14,4,-5,-17, -53,-34,-21,-11,-28,-14,-24,-43}};

static U64 rng_state = 0x9E3779B97F4A7C15ULL;
static U64 rnd64() {
    U64 z = (rng_state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static void initTables() {
    for (int s = 0; s < 64; s++) {
        int r = s >> 3, f = s & 7;
        knightAtt[s] = kingAtt[s] = pawnAtt[0][s] = pawnAtt[1][s] = 0;
        static const int kn[8][2] = {{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
        for (auto &d : kn) { int rr = r + d[0], ff = f + d[1]; if (rr >= 0 && rr < 8 && ff >= 0 && ff < 8) knightAtt[s] |= bit(rr * 8 + ff); }
        for (int dr = -1; dr <= 1; dr++) for (int df = -1; df <= 1; df++) {
            if (!dr && !df) continue;
            int rr = r + dr, ff = f + df;
            if (rr >= 0 && rr < 8 && ff >= 0 && ff < 8) kingAtt[s] |= bit(rr * 8 + ff);
        }
        for (int df = -1; df <= 1; df += 2) {
            if (f + df < 0 || f + df > 7) continue;
            if (r < 7) pawnAtt[WHITE][s] |= bit((r + 1) * 8 + f + df);
            if (r > 0) pawnAtt[BLACK][s] |= bit((r - 1) * 8 + f + df);
        }
        fileEx[s] = diagEx[s] = antiEx[s] = 0;
        for (int rr = 0; rr < 8; rr++) if (rr != r) fileEx[s] |= bit(rr * 8 + f);
        for (int k = -7; k <= 7; k++) {
            if (!k) continue;
            int rr = r + k, ff = f + k; if (rr >= 0 && rr < 8 && ff >= 0 && ff < 8) diagEx[s] |= bit(rr * 8 + ff);
            ff = f - k; if (rr >= 0 && rr < 8 && ff >= 0 && ff < 8) antiEx[s] |= bit(rr * 8 + ff);
        }
        passedMask[0][s] = passedMask[1][s] = 0;
        for (int rr = 0; rr < 8; rr++) for (int ff = max(0, f - 1); ff <= min(7, f + 1); ff++) {
            if (rr > r) passedMask[WHITE][s] |= bit(rr * 8 + ff);
            if (rr < r) passedMask[BLACK][s] |= bit(rr * 8 + ff);
        }
    }
    for (int f = 0; f < 8; f++) {
        fileBB[f] = FILE_A << f;
        adjFiles[f] = (f > 0 ? FILE_A << (f - 1) : 0) | (f < 7 ? FILE_A << (f + 1) : 0);
        for (int o = 0; o < 256; o++) {
            int a = 0;
            for (int x = f + 1; x < 8; x++) { a |= 1 << x; if (o >> x & 1) break; }
            for (int x = f - 1; x >= 0; x--) { a |= 1 << x; if (o >> x & 1) break; }
            rankAttT[f][o] = (uint8_t)a;
        }
    }
    for (int p = 0; p < 12; p++) for (int s = 0; s < 64; s++) Zpc[p][s] = rnd64();
    for (int i = 0; i < 8; i++) Zep[i] = rnd64();
    for (int i = 0; i < 16; i++) Zcas[i] = rnd64();
    Zside = rnd64();
    for (int s = 0; s < 64; s++) castleMask[s] = 15;
    castleMask[0] &= ~2; castleMask[4] &= ~3; castleMask[7] &= ~1;
    castleMask[56] &= ~8; castleMask[60] &= ~12; castleMask[63] &= ~4;
    for (int t = 0; t < 6; t++) for (int s = 0; s < 64; s++) {
        pstMg[t][s] = MGV[t] + MGT[t][s ^ 56];  pstEg[t][s] = EGV[t] + EGT[t][s ^ 56];
        pstMg[t + 6][s] = -(MGV[t] + MGT[t][s]); pstEg[t + 6][s] = -(EGV[t] + EGT[t][s]);
    }
    for (int d = 1; d < 64; d++) for (int m = 1; m < 64; m++) LMR[d][m] = (int)(0.75 + log((double)d) * log((double)m) / 2.25);
}

static inline U64 lineAtt(U64 occ, int sq, U64 mask) {
    U64 s = bit(sq), f = occ & mask, r = __builtin_bswap64(f);
    f -= s; r -= __builtin_bswap64(s);
    f ^= __builtin_bswap64(r);
    return f & mask;
}
static inline U64 rankAtt(U64 occ, int sq) { return (U64)rankAttT[sq & 7][(occ >> (sq & 56)) & 255] << (sq & 56); }
static inline U64 rookAtt(U64 occ, int sq) { return lineAtt(occ, sq, fileEx[sq]) | rankAtt(occ, sq); }
static inline U64 bishopAtt(U64 occ, int sq) { return lineAtt(occ, sq, diagEx[sq]) | lineAtt(occ, sq, antiEx[sq]); }

// ------------------------------------------------------------------ position
struct Pos {
    U64 bb[12], col[2], occ, key;
    uint8_t sq[64];
    int side, castle, ep, half;
    int mg, eg, phase;
    inline void put(int pc, int s) {
        U64 b = bit(s); bb[pc] |= b; col[pc >= 6] |= b; occ |= b; sq[s] = (uint8_t)pc;
        key ^= Zpc[pc][s]; mg += pstMg[pc][s]; eg += pstEg[pc][s]; phase += PH[pc % 6];
    }
    inline void del(int pc, int s) {
        U64 b = bit(s); bb[pc] ^= b; col[pc >= 6] ^= b; occ ^= b; sq[s] = EMPTY;
        key ^= Zpc[pc][s]; mg -= pstMg[pc][s]; eg -= pstEg[pc][s]; phase -= PH[pc % 6];
    }
};

static inline U64 attackersTo(const Pos &p, int s, U64 occ) {
    return (pawnAtt[BLACK][s] & p.bb[PAWN]) | (pawnAtt[WHITE][s] & p.bb[PAWN + 6]) |
           (knightAtt[s] & (p.bb[KNIGHT] | p.bb[KNIGHT + 6])) | (kingAtt[s] & (p.bb[KING] | p.bb[KING + 6])) |
           (bishopAtt(occ, s) & (p.bb[BISHOP] | p.bb[BISHOP + 6] | p.bb[QUEEN] | p.bb[QUEEN + 6])) |
           (rookAtt(occ, s) & (p.bb[ROOK] | p.bb[ROOK + 6] | p.bb[QUEEN] | p.bb[QUEEN + 6]));
}
static inline bool attacked(const Pos &p, int s, int by) {
    return (pawnAtt[by ^ 1][s] & p.bb[PAWN + 6 * by]) || (knightAtt[s] & p.bb[KNIGHT + 6 * by]) ||
           (kingAtt[s] & p.bb[KING + 6 * by]) ||
           (bishopAtt(p.occ, s) & (p.bb[BISHOP + 6 * by] | p.bb[QUEEN + 6 * by])) ||
           (rookAtt(p.occ, s) & (p.bb[ROOK + 6 * by] | p.bb[QUEEN + 6 * by]));
}
static inline bool inCheck(const Pos &p) { return attacked(p, lsb(p.bb[KING + 6 * p.side]), p.side ^ 1); }

static bool setFen(Pos &p, const string &fen) {
    memset(&p, 0, sizeof p);
    for (int s = 0; s < 64; s++) p.sq[s] = EMPTY;
    p.ep = -1;
    istringstream is(fen);
    string board, side, cas, ep; int half = 0, full = 1;
    if (!(is >> board >> side)) return false;
    is >> cas >> ep >> half >> full;
    int r = 7, f = 0;
    for (char ch : board) {
        if (ch == '/') { r--; f = 0; }
        else if (isdigit((unsigned char)ch)) f += ch - '0';
        else {
            size_t idx = string("PNBRQKpnbrqk").find(ch);
            if (idx == string::npos || r < 0 || f > 7) return false;
            p.put((int)idx, r * 8 + f); f++;
        }
    }
    if (!p.bb[KING] || !p.bb[KING + 6]) return false;
    p.side = side == "b" ? BLACK : WHITE;
    if (p.side == BLACK) p.key ^= Zside;
    for (char ch : cas) { if (ch == 'K') p.castle |= 1; if (ch == 'Q') p.castle |= 2; if (ch == 'k') p.castle |= 4; if (ch == 'q') p.castle |= 8; }
    p.key ^= Zcas[p.castle];
    if (ep.size() == 2 && ep[0] >= 'a' && ep[0] <= 'h') { p.ep = (ep[1] - '1') * 8 + (ep[0] - 'a'); p.key ^= Zep[p.ep & 7]; }
    p.half = half;
    return true;
}

// pseudo-legal move generation
static inline void addm(Move *&m, int f, int t, int fl) { *m++ = mk(f, t, fl); }
static int genMoves(const Pos &p, Move *list, bool caps) {
    Move *m = list;
    int us = p.side, them = us ^ 1;
    U64 own = p.col[us], enemy = p.col[them], empty = ~p.occ, pawns = p.bb[PAWN + 6 * us];
    int up = us == WHITE ? 8 : -8;
    U64 promoRank = us == WHITE ? 0xFF00000000000000ULL : 0xFFULL;
    U64 third = us == WHITE ? 0x0000000000FF0000ULL : 0x0000FF0000000000ULL;
    U64 single = (us == WHITE ? pawns << 8 : pawns >> 8) & empty;
    U64 dbl = (us == WHITE ? (single & third) << 8 : (single & third) >> 8) & empty;
    U64 b = single & promoRank;
    while (b) {
        int to = poplsb(b);
        if (caps) addm(m, to - up, to, F_PROMO + 3);
        else for (int k = 3; k >= 0; k--) addm(m, to - up, to, F_PROMO + k);
    }
    if (!caps) {
        b = single & ~promoRank; while (b) { int to = poplsb(b); addm(m, to - up, to, F_QUIET); }
        b = dbl; while (b) { int to = poplsb(b); addm(m, to - 2 * up, to, F_DOUBLE); }
    }
    U64 ps = pawns;
    while (ps) {
        int from = poplsb(ps);
        U64 att = pawnAtt[us][from] & enemy;
        while (att) {
            int to = poplsb(att);
            if (bit(to) & promoRank) {
                if (caps) addm(m, from, to, F_PROMO + 4 + 3);
                else for (int k = 3; k >= 0; k--) addm(m, from, to, F_PROMO + 4 + k);
            } else addm(m, from, to, F_CAPTURE);
        }
        if (p.ep >= 0 && (pawnAtt[us][from] & bit(p.ep))) addm(m, from, p.ep, F_EP);
    }
    for (int t = KNIGHT; t <= KING; t++) {
        U64 pcs = p.bb[t + 6 * us];
        while (pcs) {
            int from = poplsb(pcs);
            U64 att;
            switch (t) {
                case KNIGHT: att = knightAtt[from]; break;
                case BISHOP: att = bishopAtt(p.occ, from); break;
                case ROOK: att = rookAtt(p.occ, from); break;
                case QUEEN: att = bishopAtt(p.occ, from) | rookAtt(p.occ, from); break;
                default: att = kingAtt[from]; break;
            }
            att &= caps ? enemy : ~own;
            while (att) { int to = poplsb(att); addm(m, from, to, (bit(to) & enemy) ? F_CAPTURE : F_QUIET); }
        }
    }
    if (!caps) {
        if (us == WHITE) {
            if ((p.castle & 1) && !(p.occ & (bit(5) | bit(6))) && !attacked(p, 4, BLACK) && !attacked(p, 5, BLACK) && !attacked(p, 6, BLACK)) addm(m, 4, 6, F_KCASTLE);
            if ((p.castle & 2) && !(p.occ & (bit(1) | bit(2) | bit(3))) && !attacked(p, 4, BLACK) && !attacked(p, 3, BLACK) && !attacked(p, 2, BLACK)) addm(m, 4, 2, F_QCASTLE);
        } else {
            if ((p.castle & 4) && !(p.occ & (bit(61) | bit(62))) && !attacked(p, 60, WHITE) && !attacked(p, 61, WHITE) && !attacked(p, 62, WHITE)) addm(m, 60, 62, F_KCASTLE);
            if ((p.castle & 8) && !(p.occ & (bit(57) | bit(58) | bit(59))) && !attacked(p, 60, WHITE) && !attacked(p, 59, WHITE) && !attacked(p, 58, WHITE)) addm(m, 60, 58, F_QCASTLE);
        }
    }
    return (int)(m - list);
}

// returns false if the move leaves own king in check (position then invalid)
static bool makeMove(Pos &p, Move m) {
    int from = mfrom(m), to = mto(m), fl = mflag(m), us = p.side;
    int pc = p.sq[from], type = pc % 6;
    if (p.ep >= 0) p.key ^= Zep[p.ep & 7];
    p.key ^= Zcas[p.castle];
    p.half++; p.ep = -1;
    if (fl & 4) {
        int cs = to; if (fl == F_EP) cs = us == WHITE ? to - 8 : to + 8;
        p.del(p.sq[cs], cs); p.half = 0;
    }
    p.del(pc, from);
    if (fl & 8) p.put(KNIGHT + (fl & 3) + 6 * us, to); else p.put(pc, to);
    if (type == PAWN) { p.half = 0; if (fl == F_DOUBLE) { p.ep = (from + to) / 2; p.key ^= Zep[p.ep & 7]; } }
    if (fl == F_KCASTLE) { int r = ROOK + 6 * us; p.del(r, to + 1); p.put(r, to - 1); }
    else if (fl == F_QCASTLE) { int r = ROOK + 6 * us; p.del(r, to - 2); p.put(r, to + 1); }
    p.castle &= castleMask[from] & castleMask[to];
    p.key ^= Zcas[p.castle];
    if (attacked(p, lsb(p.bb[KING + 6 * us]), us ^ 1)) return false;
    p.side ^= 1; p.key ^= Zside;
    return true;
}
static void makeNull(Pos &p) {
    if (p.ep >= 0) { p.key ^= Zep[p.ep & 7]; p.ep = -1; }
    p.side ^= 1; p.key ^= Zside; p.half++;
}

static string moveStr(Move m) {
    string s;
    s += char('a' + (mfrom(m) & 7)); s += char('1' + (mfrom(m) >> 3));
    s += char('a' + (mto(m) & 7)); s += char('1' + (mto(m) >> 3));
    if (mflag(m) & 8) s += "nbrq"[mflag(m) & 3];
    return s;
}

static int see(const Pos &p, Move m) {
    int from = mfrom(m), to = mto(m), fl = mflag(m);
    int gain[34], d = 0;
    int victim = fl == F_EP ? PAWN : (p.sq[to] == EMPTY ? -1 : p.sq[to] % 6);
    gain[0] = victim < 0 ? 0 : SEEV[victim];
    int cur = p.sq[from] % 6;
    U64 occ = p.occ ^ bit(from);
    if (fl == F_EP) occ ^= bit(p.side == WHITE ? to - 8 : to + 8);
    U64 att = attackersTo(p, to, occ) & occ;
    U64 diagSl = p.bb[BISHOP] | p.bb[BISHOP + 6] | p.bb[QUEEN] | p.bb[QUEEN + 6];
    U64 orthSl = p.bb[ROOK] | p.bb[ROOK + 6] | p.bb[QUEEN] | p.bb[QUEEN + 6];
    int side = p.side ^ 1;
    auto lva = [&](int &t) -> U64 {
        U64 mine = att & p.col[side];
        if (!mine) return 0;
        for (t = PAWN; t <= KING; t++) { U64 x = mine & (p.bb[t] | p.bb[t + 6]); if (x) return x & -x; }
        return 0;
    };
    int t = 0; U64 fs = lva(t);
    while (fs) {
        d++;
        gain[d] = SEEV[cur] - gain[d - 1];
        if (max(-gain[d - 1], gain[d]) < 0) break;
        occ ^= fs; att ^= fs;
        att |= (bishopAtt(occ, to) & diagSl) | (rookAtt(occ, to) & orthSl);
        att &= occ;
        cur = t; side ^= 1;
        fs = lva(t);
        if (d >= 32) break;
    }
    while (--d > 0) gain[d - 1] = -max(-gain[d - 1], gain[d]);
    return gain[0];
}

// ------------------------------------------------------------------ evaluation
static const int passedMg[8] = {0, 0, 5, 10, 20, 35, 60, 0}, passedEg[8] = {0, 0, 10, 20, 40, 70, 120, 0};
static int evaluate(const Pos &p) {
    int mg = p.mg, eg = p.eg;
    U64 occ = p.occ;
    for (int c = 0; c < 2; c++) {
        int tm = 0, te = 0, sg = c == WHITE ? 1 : -1;
        U64 own = p.col[c], myP = p.bb[PAWN + 6 * c], opP = p.bb[PAWN + 6 * (c ^ 1)];
        U64 opPAtt = c == WHITE ? (((opP >> 7) & ~FILE_A) | ((opP >> 9) & ~FILE_H))
                                : (((opP << 7) & ~FILE_H) | ((opP << 9) & ~FILE_A));
        U64 safe = ~own & ~opPAtt;
        if (popcnt(p.bb[BISHOP + 6 * c]) >= 2) { tm += 22; te += 40; }
        U64 ps = myP;
        while (ps) {
            int s = poplsb(ps), f = s & 7, rel = c == WHITE ? (s >> 3) : 7 - (s >> 3);
            if (!(passedMask[c][s] & opP)) { tm += passedMg[rel]; te += passedEg[rel]; }
            if (!(adjFiles[f] & myP)) { tm -= 8; te -= 12; }
            if (popcnt(myP & fileBB[f]) > 1) { tm -= 5; te -= 10; }
        }
        U64 pcs = p.bb[KNIGHT + 6 * c];
        while (pcs) { int s = poplsb(pcs); int n = popcnt(knightAtt[s] & safe); tm += (n - 4) * 4; te += (n - 4) * 4; }
        pcs = p.bb[BISHOP + 6 * c];
        while (pcs) { int s = poplsb(pcs); int n = popcnt(bishopAtt(occ, s) & safe); tm += (n - 6) * 4; te += (n - 6) * 4; }
        pcs = p.bb[ROOK + 6 * c];
        while (pcs) {
            int s = poplsb(pcs), f = s & 7; int n = popcnt(rookAtt(occ, s) & safe);
            tm += (n - 7) * 2; te += (n - 7) * 4;
            if (!(fileBB[f] & myP)) { if (fileBB[f] & opP) { tm += 10; te += 6; } else { tm += 20; te += 10; } }
        }
        pcs = p.bb[QUEEN + 6 * c];
        while (pcs) { int s = poplsb(pcs); int n = popcnt((bishopAtt(occ, s) | rookAtt(occ, s)) & safe); tm += (n - 14); te += (n - 14) * 2; }
        int ks = lsb(p.bb[KING + 6 * c]);
        tm += 6 * popcnt(kingAtt[ks] & myP);
        if (!(fileBB[ks & 7] & myP)) tm -= 15;
        mg += sg * tm; eg += sg * te;
    }
    int ph = min(p.phase, 24);
    int sc = (mg * ph + eg * (24 - ph)) / 24;
    return (p.side == WHITE ? sc : -sc) + 12;
}

// ------------------------------------------------------------------ transposition table
struct TTEntry { atomic<U64> k, d; };
static TTEntry *g_tt = nullptr;
static U64 g_ttMask = 0;
static int g_ttAge = 0;
static void ttClear() { for (U64 i = 0; i <= g_ttMask; i++) { g_tt[i].k.store(0, memory_order_relaxed); g_tt[i].d.store(0, memory_order_relaxed); } g_ttAge = 0; }
static void ttResize(size_t mb) {
    delete[] g_tt;
    size_t n = 1;
    while (n * 2 * sizeof(TTEntry) <= mb * 1024 * 1024) n *= 2;
    g_tt = new TTEntry[n]; g_ttMask = n - 1; ttClear();
}
struct TTData { Move move; int score, depth, flag; };
static bool ttProbe(U64 key, TTData &t, int ply) {
    TTEntry &e = g_tt[key & g_ttMask];
    U64 d = e.d.load(memory_order_relaxed), k = e.k.load(memory_order_relaxed);
    if ((k ^ d) != key || !((d >> 40) & 3)) return false;
    t.move = (Move)(d & 0xFFFF); t.score = (int16_t)((d >> 16) & 0xFFFF); t.depth = (int)((d >> 32) & 0xFF); t.flag = (int)((d >> 40) & 3);
    if (t.score >= MATE_BOUND) t.score -= ply; else if (t.score <= -MATE_BOUND) t.score += ply;
    return true;
}
static void ttStore(U64 key, Move mv, int score, int depth, int flag, int ply) {
    TTEntry &e = g_tt[key & g_ttMask];
    U64 od = e.d.load(memory_order_relaxed), ok = e.k.load(memory_order_relaxed);
    bool valid = ((od >> 40) & 3) != 0, same = valid && ((ok ^ od) == key);
    int oDepth = (int)((od >> 32) & 0xFF), oAge = (int)((od >> 48) & 0xFF);
    if (same) { if (!mv) mv = (Move)(od & 0xFFFF); if (oDepth > depth + 3 && flag != TT_EXACT && oAge == (g_ttAge & 0xFF)) return; }
    else if (valid && oAge == (g_ttAge & 0xFF) && oDepth > depth + 2) return;
    if (score >= MATE_BOUND) score += ply; else if (score <= -MATE_BOUND) score -= ply;
    U64 d = (U64)mv | ((U64)(uint16_t)(int16_t)score << 16) | ((U64)(depth & 0xFF) << 32) | ((U64)flag << 40) | ((U64)(g_ttAge & 0xFF) << 48);
    e.d.store(d, memory_order_relaxed); e.k.store(key ^ d, memory_order_relaxed);
}
static int ttHashfull() {
    int n = 0, lim = (int)min<U64>(1000, g_ttMask + 1);
    for (int i = 0; i < lim; i++) { U64 d = g_tt[i].d.load(memory_order_relaxed); if (((d >> 40) & 3) && ((d >> 48) & 0xFF) == (U64)(g_ttAge & 0xFF)) n++; }
    return n * 1000 / lim;
}

// ------------------------------------------------------------------ search
struct Limits { int depth = MAXPLY - 1; U64 nodes = 0; int64_t soft = 0, hard = 0; bool timed = false, infinite = false; };
static atomic<bool> g_stop(false);
static Limits g_lim;
static chrono::steady_clock::time_point g_start;
static int64_t elapsedMs() { return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - g_start).count(); }

struct Thread;
static vector<unique_ptr<Thread>> g_threads;
static U64 totalNodes();

struct Thread {
    int id;
    atomic<U64> nodes;
    int seldepth = 0, rootDepth = 0, completedDepth = 0, bestScore = 0, rootLegal = 0;
    Pos root; int histBase = 0;
    U64 hist[MAXPLY + 300];
    Move pv[MAXPLY + 2][MAXPLY + 2]; int pvLen[MAXPLY + 2];
    Move killers[MAXPLY + 2][2]; int16_t history[2][64][64]; Move counter[4096];
    int sEval[MAXPLY + 2]; Move cur[MAXPLY + 2];
    Move bestMove = 0;

    Thread(int i) : id(i), nodes(0) { clearAll(); }
    void clearAll() {
        memset(killers, 0, sizeof killers); memset(history, 0, sizeof history); memset(counter, 0, sizeof counter);
        memset(pv, 0, sizeof pv); memset(pvLen, 0, sizeof pvLen); memset(cur, 0, sizeof cur);
    }
    inline void countNode() { nodes.store(nodes.load(memory_order_relaxed) + 1, memory_order_relaxed); }
    inline U64 nodeCount() const { return nodes.load(memory_order_relaxed); }

    void checkTime() {
        if (rootDepth > 1) {
            if (g_lim.timed && elapsedMs() >= g_lim.hard) g_stop = true;
            if (g_lim.nodes && totalNodes() >= g_lim.nodes) g_stop = true;
        }
    }
    bool isDraw(const Pos &p, int ply) const {
        if (p.half >= 100) return true;
        int idx = histBase + ply, lim = min(p.half, idx);
        for (int i = 2; i <= lim; i += 2) if (hist[idx - i] == p.key) return true;
        if (!(p.bb[PAWN] | p.bb[PAWN + 6] | p.bb[ROOK] | p.bb[ROOK + 6] | p.bb[QUEEN] | p.bb[QUEEN + 6]))
            if (popcnt(p.bb[KNIGHT] | p.bb[KNIGHT + 6] | p.bb[BISHOP] | p.bb[BISHOP + 6]) <= 1) return true;
        return false;
    }

    int qsearch(const Pos &p, int alpha, int beta, int ply) {
        countNode();
        if (id == 0 && (nodeCount() & 2047) == 0) checkTime();
        if (g_stop.load(memory_order_relaxed)) return 0;
        if (ply > seldepth) seldepth = ply;
        if (ply >= MAXPLY - 1) return evaluate(p);
        if (isDraw(p, ply)) return 0;
        bool chk = inCheck(p);
        TTData tt; Move ttMove = 0;
        if (ttProbe(p.key, tt, ply)) {
            ttMove = tt.move;
            if (beta - alpha == 1) {
                if (tt.flag == TT_EXACT || (tt.flag == TT_LOWER && tt.score >= beta) || (tt.flag == TT_UPPER && tt.score <= alpha)) return tt.score;
            }
        }
        int origAlpha = alpha, best, stand = 0;
        if (!chk) { stand = evaluate(p); best = stand; if (stand >= beta) return stand; if (stand > alpha) alpha = stand; }
        else best = -MATE + ply;
        Move list[256]; int sc[256];
        int n = genMoves(p, list, !chk);
        for (int i = 0; i < n; i++) {
            Move m = list[i]; int fl = mflag(m);
            int v = fl == F_EP ? PAWN : (p.sq[mto(m)] == EMPTY ? -1 : p.sq[mto(m)] % 6);
            sc[i] = (m == ttMove ? 100000 : 0) + (v >= 0 ? v * 16 - p.sq[mfrom(m)] % 6 + 10 : 0) + ((fl & 8) ? 8 : 0);
        }
        int legal = 0;
        for (int i = 0; i < n; i++) {
            int bi = i; for (int j = i + 1; j < n; j++) if (sc[j] > sc[bi]) bi = j;
            swap(list[i], list[bi]); swap(sc[i], sc[bi]);
            Move m = list[i];
            if (!chk && !(mflag(m) & 8)) {
                int vic = mflag(m) == F_EP ? PAWN : p.sq[mto(m)] % 6;
                if (stand + 200 + SEEV[vic] < alpha) continue;
                if (see(p, m) < 0) continue;
            }
            Pos c = p;
            if (!makeMove(c, m)) continue;
            legal++;
            hist[histBase + ply + 1] = c.key;
            int score = -qsearch(c, -beta, -alpha, ply + 1);
            if (g_stop.load(memory_order_relaxed)) return 0;
            if (score > best) { best = score; if (score > alpha) { alpha = score; if (score >= beta) break; } }
        }
        if (chk && legal == 0) return -MATE + ply;
        ttStore(p.key, 0, best, 0, best >= beta ? TT_LOWER : (best > origAlpha ? TT_EXACT : TT_UPPER), ply);
        return best;
    }

    static inline void histUpdate(int16_t &h, int bonus) { int v = h; v += bonus - v * abs(bonus) / 16384; h = (int16_t)v; }

    int search(const Pos &p, int depth, int alpha, int beta, int ply, bool canNull) {
        pvLen[ply] = ply;
        bool pvNode = beta - alpha > 1, isRoot = ply == 0;
        bool chk = inCheck(p);
        if (chk) depth++;
        if (depth <= 0) return qsearch(p, alpha, beta, ply);
        countNode();
        if (id == 0 && (nodeCount() & 2047) == 0) checkTime();
        if (g_stop.load(memory_order_relaxed)) return 0;
        if (ply > seldepth) seldepth = ply;
        int us = p.side;
        if (!isRoot) {
            if (isDraw(p, ply)) return 0;
            if (ply >= MAXPLY - 1) return evaluate(p);
            alpha = max(alpha, -MATE + ply); beta = min(beta, MATE - ply - 1);
            if (alpha >= beta) return alpha;
        }
        TTData tt; Move ttMove = 0; bool ttHit = ttProbe(p.key, tt, ply);
        if (ttHit) {
            ttMove = tt.move;
            if (!pvNode && tt.depth >= depth && p.half < 90 &&
                (tt.flag == TT_EXACT || (tt.flag == TT_LOWER && tt.score >= beta) || (tt.flag == TT_UPPER && tt.score <= alpha)))
                return tt.score;
        }
        int eval = NOEVAL;
        if (!chk) eval = evaluate(p);
        sEval[ply] = eval;
        bool improving = !chk && ply >= 2 && sEval[ply - 2] != NOEVAL && eval > sEval[ply - 2];

        if (!pvNode && !chk) {
            if (depth <= 7 && eval - 80 * depth >= beta && abs(beta) < MATE_BOUND) return eval;
            if (depth <= 2 && eval + 250 + 150 * (depth - 1) <= alpha) {
                int v = qsearch(p, alpha, alpha + 1, ply);
                if (v <= alpha) return v;
            }
            U64 npm = p.col[us] & ~(p.bb[PAWN + 6 * us] | p.bb[KING + 6 * us]);
            if (canNull && depth >= 3 && eval >= beta && npm && abs(beta) < MATE_BOUND) {
                int R = 3 + depth / 3 + min((eval - beta) / 180, 3);
                Pos c = p; makeNull(c);
                hist[histBase + ply + 1] = c.key; cur[ply] = 0;
                int score = -search(c, depth - 1 - R, -beta, -beta + 1, ply + 1, false);
                if (g_stop.load(memory_order_relaxed)) return 0;
                if (score >= beta) return score >= MATE_BOUND ? beta : score;
            }
        }
        if (depth >= 5 && !ttMove) depth--;

        Move list[256]; int sc[256];
        int n = genMoves(p, list, false);
        Move prev = ply > 0 ? cur[ply - 1] : 0;
        Move cm = prev ? counter[prev & 4095] : 0;
        for (int i = 0; i < n; i++) {
            Move m = list[i]; int fl = mflag(m);
            if (m == ttMove) sc[i] = 2000000;
            else if (fl & 4) {
                int v = fl == F_EP ? PAWN : p.sq[mto(m)] % 6, a = p.sq[mfrom(m)] % 6;
                int mvv = v * 16 - a + ((fl & 8) ? 8 : 0);
                bool good = SEEV[v] >= SEEV[a] || see(p, m) >= 0;
                sc[i] = good ? 1000000 + mvv : -1000000 + mvv;
            } else if (fl & 8) sc[i] = (fl & 3) == 3 ? 1000100 : -500000 + (fl & 3);
            else if (m == killers[ply][0]) sc[i] = 900000;
            else if (m == killers[ply][1]) sc[i] = 800000;
            else if (m == cm) sc[i] = 700000;
            else sc[i] = history[us][mfrom(m)][mto(m)];
        }
        int best = -INF, legal = 0, origAlpha = alpha, nq = 0;
        Move bestMv = 0, quiets[64];
        for (int i = 0; i < n; i++) {
            int bi = i; for (int j = i + 1; j < n; j++) if (sc[j] > sc[bi]) bi = j;
            swap(list[i], list[bi]); swap(sc[i], sc[bi]);
            Move m = list[i]; int fl = mflag(m);
            bool cap = fl & 4, promo = fl & 8, quiet = !cap && !promo;
            if (!isRoot && legal > 0 && best > -MATE_BOUND && !chk) {
                if (quiet) {
                    if (depth <= 6 && eval + 90 + 90 * depth <= alpha) continue;
                    if (!pvNode && depth <= 6 && legal >= (3 + depth * depth) / (improving ? 1 : 2)) continue;
                } else if (cap && !promo && depth <= 6 && sc[i] < 0 && see(p, m) < -80 * depth) continue;
            }
            Pos c = p;
            if (!makeMove(c, m)) continue;
            legal++;
            hist[histBase + ply + 1] = c.key; cur[ply] = m;
            int newDepth = depth - 1, score;
            if (legal == 1) score = -search(c, newDepth, -beta, -alpha, ply + 1, true);
            else {
                int r = 0;
                if (depth >= 3 && legal >= 2 && !promo && (quiet || sc[i] < 0)) {
                    r = LMR[min(depth, 63)][min(legal, 63)];
                    if (pvNode) r--;
                    if (!improving) r++;
                    if (quiet && (m == killers[ply][0] || m == killers[ply][1] || m == cm)) r--;
                    if (quiet) r -= history[us][mfrom(m)][mto(m)] / 6000;
                    if (inCheck(c)) r--;
                    r = max(0, min(r, newDepth - 1));
                }
                score = -search(c, newDepth - r, -alpha - 1, -alpha, ply + 1, true);
                if (score > alpha && r > 0) score = -search(c, newDepth, -alpha - 1, -alpha, ply + 1, true);
                if (score > alpha && score < beta) score = -search(c, newDepth, -beta, -alpha, ply + 1, true);
            }
            if (g_stop.load(memory_order_relaxed)) return 0;
            if (score > best) {
                best = score;
                if (score > alpha) {
                    bestMv = m; alpha = score;
                    pv[ply][ply] = m;
                    for (int j = ply + 1; j < pvLen[ply + 1]; j++) pv[ply][j] = pv[ply + 1][j];
                    pvLen[ply] = max(ply + 1, pvLen[ply + 1]);
                    if (score >= beta) {
                        if (quiet) {
                            if (killers[ply][0] != m) { killers[ply][1] = killers[ply][0]; killers[ply][0] = m; }
                            if (prev) counter[prev & 4095] = m;
                            int bonus = min(depth * depth * 10, 1600);
                            histUpdate(history[us][mfrom(m)][mto(m)], bonus);
                            for (int k = 0; k < nq; k++) histUpdate(history[us][mfrom(quiets[k])][mto(quiets[k])], -bonus);
                        }
                        break;
                    }
                }
            }
            if (quiet && nq < 64) quiets[nq++] = m;
        }
        if (legal == 0) return chk ? -MATE + ply : 0;
        ttStore(p.key, bestMv, best, depth, best >= beta ? TT_LOWER : (best > origAlpha ? TT_EXACT : TT_UPPER), ply);
        return best;
    }

    void printInfo(int d, int score) {
        string pvs;
        for (int i = 0; i < pvLen[0]; i++) { pvs += moveStr(pv[0][i]); pvs += ' '; }
        char sbuf[32];
        if (abs(score) >= MATE_BOUND) snprintf(sbuf, sizeof sbuf, "mate %d", (score > 0 ? (MATE - score + 1) / 2 : -(MATE + score + 1) / 2));
        else snprintf(sbuf, sizeof sbuf, "cp %d", score);
        int64_t t = elapsedMs(); U64 nn = totalNodes();
        printf("info depth %d seldepth %d score %s nodes %llu nps %llu hashfull %d time %lld pv %s\n", d, seldepth, sbuf,
               (unsigned long long)nn, (unsigned long long)(nn * 1000 / (U64)max<int64_t>(t, 1)), ttHashfull(), (long long)t, pvs.c_str());
        fflush(stdout);
    }

    void run() {
        int prev = 0;
        Move fl[256]; int n = genMoves(root, fl, false); rootLegal = 0; bestMove = 0;
        for (int i = 0; i < n; i++) { Pos c = root; if (makeMove(c, fl[i])) { if (!bestMove) bestMove = fl[i]; rootLegal++; } }
        if (!rootLegal) return;
        for (int d = 1; d <= g_lim.depth; d++) {
            if (id > 0 && d > 1 && ((d + id) % 3 == 0)) continue;
            rootDepth = d; seldepth = 0;
            int delta = 18, alpha = -INF, beta = INF, score;
            if (d >= 5) { alpha = max(prev - delta, -INF); beta = min(prev + delta, INF); }
            while (true) {
                score = search(root, d, alpha, beta, 0, true);
                if (g_stop.load()) break;
                if (score <= alpha) { beta = (alpha + beta) / 2; alpha = max(score - delta, -INF); }
                else if (score >= beta) beta = min(score + delta, INF);
                else break;
                delta += delta / 2 + 5;
                if (delta > 600) { alpha = -INF; beta = INF; }
            }
            if (g_stop.load()) break;
            prev = score; bestScore = score; completedDepth = d;
            if (pvLen[0] > 0) bestMove = pv[0][0];
            if (id == 0) {
                printInfo(d, score);
                if (g_lim.timed && !g_lim.infinite) {
                    int64_t el = elapsedMs();
                    if (el >= g_lim.soft * 6 / 10) break;
                    if (rootLegal == 1 && d >= 2) break;
                }
                if (abs(score) >= MATE_BOUND && d >= 2 && !g_lim.infinite && (MATE - abs(score)) * 2 <= d && g_lim.timed) break;
            }
        }
    }
};
static U64 totalNodes() { U64 n = 0; for (auto &t : g_threads) n += t->nodeCount(); return n; }

// ------------------------------------------------------------------ UCI
static Pos g_root; static vector<U64> g_gameKeys;
static int g_hashMB = 64, g_nthreads = 1, g_overhead = 30;
static thread g_searchThread;
static bool g_searching = false;

static void setThreads(int n) {
    n = max(1, min(n, 256)); g_nthreads = n;
    g_threads.clear();
    for (int i = 0; i < n; i++) g_threads.emplace_back(new Thread(i));
}
static void startpos() {
    setFen(g_root, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    g_gameKeys.assign(1, g_root.key);
}
static void searchMain() {
    g_ttAge++;
    for (auto &t : g_threads) {
        t->root = g_root; t->nodes.store(0);
        size_t n = g_gameKeys.size(); size_t start = n > 200 ? n - 200 : 0;
        t->histBase = 0;
        for (size_t i = start; i < n; i++) t->hist[t->histBase++] = g_gameKeys[i];
        t->histBase--;
        memset(t->killers, 0, sizeof t->killers); memset(t->pvLen, 0, sizeof t->pvLen);
        for (int i = 0; i < 4096; i++) t->counter[i] = 0;
        for (int c = 0; c < 2; c++) for (int a = 0; a < 64; a++) for (int b = 0; b < 64; b++) t->history[c][a][b] /= 2;
        t->completedDepth = 0;
    }
    vector<thread> helpers;
    for (int i = 1; i < (int)g_threads.size(); i++) helpers.emplace_back([i]() { g_threads[i]->run(); });
    g_threads[0]->run();
    if (g_lim.infinite) while (!g_stop.load()) this_thread::sleep_for(chrono::milliseconds(1));
    g_stop = true;
    for (auto &h : helpers) h.join();
    Move bm = g_threads[0]->bestMove;
    printf("bestmove %s\n", bm ? moveStr(bm).c_str() : "0000");
    fflush(stdout);
}
static void stopSearch() {
    if (g_searching) { g_stop = true; if (g_searchThread.joinable()) g_searchThread.join(); g_searching = false; }
}
static void waitSearch() {
    if (g_searching) { if (g_searchThread.joinable()) g_searchThread.join(); g_searching = false; }
}

static U64 perft(const Pos &p, int depth) {
    Move l[256]; int n = genMoves(p, l, false); U64 c = 0;
    for (int i = 0; i < n; i++) {
        Pos q = p; if (!makeMove(q, l[i])) continue;
        c += depth <= 1 ? 1 : perft(q, depth - 1);
    }
    return c;
}

static void doPosition(istringstream &is) {
    string tok, fen; is >> tok;
    if (tok == "startpos") { startpos(); is >> tok; }
    else if (tok == "fen") {
        while (is >> tok && tok != "moves") fen += tok + " ";
        Pos p; if (!setFen(p, fen)) return;
        g_root = p; g_gameKeys.assign(1, g_root.key);
    } else return;
    if (tok == "moves") {
        string ms;
        while (is >> ms) {
            Move l[256]; int n = genMoves(g_root, l, false); bool ok = false;
            for (int i = 0; i < n; i++) if (moveStr(l[i]) == ms) {
                Pos q = g_root; if (makeMove(q, l[i])) { g_root = q; g_gameKeys.push_back(q.key); ok = true; }
                break;
            }
            if (!ok) break;
        }
    }
}

static void doGo(istringstream &is) {
    stopSearch();
    string tok; int64_t wt = -1, bt = -1, wi = 0, bi = 0, mt = -1; int mtg = 0;
    g_lim = Limits();
    bool perftMode = false; int perftDepth = 0;
    while (is >> tok) {
        if (tok == "wtime") is >> wt; else if (tok == "btime") is >> bt;
        else if (tok == "winc") is >> wi; else if (tok == "binc") is >> bi;
        else if (tok == "movestogo") is >> mtg; else if (tok == "movetime") is >> mt;
        else if (tok == "depth") is >> g_lim.depth; else if (tok == "nodes") is >> g_lim.nodes;
        else if (tok == "infinite") g_lim.infinite = true;
        else if (tok == "perft") { perftMode = true; is >> perftDepth; }
    }
    if (perftMode) {
        Move l[256]; int n = genMoves(g_root, l, false); U64 tot = 0;
        for (int i = 0; i < n; i++) {
            Pos q = g_root; if (!makeMove(q, l[i])) continue;
            U64 c = perftDepth <= 1 ? 1 : perft(q, perftDepth - 1); tot += c;
            printf("%s: %llu\n", moveStr(l[i]).c_str(), (unsigned long long)c);
        }
        printf("\nNodes searched: %llu\n", (unsigned long long)tot); fflush(stdout); return;
    }
    g_lim.depth = max(1, min(g_lim.depth, MAXPLY - 2));
    int me = g_root.side;
    int64_t my = me == WHITE ? wt : bt, inc = me == WHITE ? wi : bi;
    if (mt >= 0) { g_lim.timed = true; g_lim.soft = g_lim.hard = max<int64_t>(1, mt - g_overhead); }
    else if (my >= 0 && !g_lim.infinite) {
        int64_t avail = max<int64_t>(1, my - g_overhead);
        int div = mtg > 0 ? min(mtg, 50) : 30;
        int64_t soft = min<int64_t>(avail / div + inc * 3 / 4, avail / 2);
        soft = max<int64_t>(soft, 1);
        g_lim.timed = true; g_lim.soft = soft; g_lim.hard = min<int64_t>(soft * 7 / 2, avail * 8 / 10);
        g_lim.hard = max<int64_t>(g_lim.hard, 1);
    }
    g_start = chrono::steady_clock::now(); g_stop = false; g_searching = true;
    g_searchThread = thread(searchMain);
}

static const char *BENCH_FENS[] = {
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
    "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
    "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
    "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
    "r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/R3KB1R w KQ - 0 9",
    "8/5k2/8/4P3/4K3/8/8/8 w - - 0 1",
    "6k1/5p2/6p1/8/7p/8/6PP/6K1 w - - 0 1",
    "r2q1rk1/ppp2ppp/2n1bn2/2b1p3/3pP3/3P1NPP/PPP1NPB1/R1BQ1RK1 b - - 0 9",
    "2kr3r/ppp2ppp/2n1b3/3pP3/8/2P2N2/PP3PPP/R1B2RK1 w - - 0 14",
    "3r2k1/pp3pp1/2p4p/q2n4/3P4/1P2P1P1/P1Q2PBP/6K1 b - - 0 24"};

static void runBench(int depth) {
    U64 total = 0; int64_t t0;
    ttResize(g_hashMB); g_start = chrono::steady_clock::now();
    for (const char *fen : BENCH_FENS) {
        Pos p; setFen(p, fen); g_root = p; g_gameKeys.assign(1, p.key);
        ttClear(); g_lim = Limits(); g_lim.depth = depth; g_stop = false;
        g_start = chrono::steady_clock::now();
        searchMain();
        total += totalNodes();
    }
    (void)t0;
    fprintf(stderr, "Total nodes: %llu\n", (unsigned long long)total);
}

int main(int argc, char **argv) {
    initTables(); ttResize(g_hashMB); setThreads(1); startpos();
    setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
    if (argc > 1 && string(argv[1]) == "bench") {
        int d = argc > 2 ? atoi(argv[2]) : 12;
        auto t = chrono::steady_clock::now();
        // bench: silence stdout info by running to /dev/null is the caller's job
        runBench(d);
        double s = chrono::duration<double>(chrono::steady_clock::now() - t).count();
        fprintf(stderr, "Time: %.2fs\n", s);
        return 0;
    }
    string line;
    while (getline(cin, line)) {
        istringstream is(line); string cmd; is >> cmd;
        if (cmd == "uci") {
            printf("id name %s\nid author LetterPunch\n", ENGINE_NAME);
            printf("option name Hash type spin default 64 min 1 max 65536\n");
            printf("option name Threads type spin default 1 min 1 max 256\n");
            printf("option name Move Overhead type spin default 30 min 0 max 5000\n");
            printf("option name Clear Hash type button\nuciok\n"); fflush(stdout);
        } else if (cmd == "isready") { printf("readyok\n"); fflush(stdout); }
        else if (cmd == "ucinewgame") { stopSearch(); ttClear(); for (auto &t : g_threads) t->clearAll(); startpos(); }
        else if (cmd == "position") { stopSearch(); doPosition(is); }
        else if (cmd == "go") doGo(is);
        else if (cmd == "stop") stopSearch();
        else if (cmd == "setoption") {
            string tok, name, val; is >> tok;
            while (is >> tok && tok != "value") name += (name.empty() ? "" : " ") + tok;
            while (is >> tok) val += (val.empty() ? "" : " ") + tok;
            stopSearch();
            if (name == "Hash") { g_hashMB = max(1, min(atoi(val.c_str()), 65536)); ttResize(g_hashMB); }
            else if (name == "Threads") setThreads(atoi(val.c_str()));
            else if (name == "Move Overhead") g_overhead = max(0, atoi(val.c_str()));
            else if (name == "Clear Hash") ttClear();
        } else if (cmd == "eval") { printf("eval (side to move): %d cp\n", evaluate(g_root)); fflush(stdout); }
        else if (cmd == "quit") { stopSearch(); return 0; }
    }
    waitSearch();   // stdin closed: let a running search finish
    return 0;
}
