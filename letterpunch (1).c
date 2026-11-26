#define _POSIX_C_SOURCE 200809L
/*
 * LetterPunch Chess Engine - Punch 1 Pocker
 * Initial C prototype, UCI interface.
 *
 * Build:
 *   gcc -O3 -std=c11 -Wall -Wextra -pedantic letterpunch.c -o letterpunch
 *
 * Run:
 *   ./letterpunch
 *
 * UCI commands supported:
 *   uci, isready, ucinewgame, position startpos [moves ...],
 *   position fen <six FEN fields> [moves ...], go depth N, stop, quit
 *
 * This is a development baseline, not a tournament-certified engine.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define MAX_MOVES 256
#define INF 32000
#define MATE 30000

enum { WHITE=0, BLACK=1 };
enum { EMPTY=0, WP, WN, WB, WR, WQ, WK, BP, BN, BB, BR, BQ, BK };
enum { QUIET=0, CAPTURE=1, EP=2, CASTLE=4, PROMO=8 };

typedef struct {
    int from, to, promo, flags;
} Move;

typedef struct {
    int b[128];                 /* 0x88 board */
    int side, castle, ep;
    int halfmove, fullmove;
} Position;

typedef struct {
    Move m;
    int score;
} ScoredMove;

static const int knight_dirs[8]={-33,-31,-18,-14,14,18,31,33};
static const int bishop_dirs[4]={-17,-15,15,17};
static const int rook_dirs[4]={-16,-1,1,16};
static const int king_dirs[8]={-17,-16,-15,-1,1,15,16,17};
static const char *piece_chars=".PNBRQKpnbrqk";
static int skill_level=2;
static int stop_search=0;
static unsigned long long nodes=0;

static int on_board(int s) { return s>=0 && s<128 && !(s&0x88); }
static int color_of(int p) {
    if (!p) return -1;
    return p<=WK ? WHITE : BLACK;
}
static int file_of(int s) { return s&7; }
static int rank_of(int s) { return s>>4; }
static int square_from_text(const char *s) {
    if (!s || s[0]<'a' || s[0]>'h' || s[1]<'1' || s[1]>'8') return -1;
    return (s[1]-'1')*16+(s[0]-'a');
}
static void square_to_text(int s, char out[3]) {
    out[0]=(char)('a'+file_of(s));
    out[1]=(char)('1'+rank_of(s));
    out[2]='\0';
}
static int piece_from_char(char c) {
    const char *p=strchr(piece_chars,c);
    return p ? (int)(p-piece_chars) : EMPTY;
}
static char promo_char(int p) {
    switch(p) {
        case WQ: case BQ: return 'q';
        case WR: case BR: return 'r';
        case WB: case BB: return 'b';
        case WN: case BN: return 'n';
        default: return 0;
    }
}
static int find_king(const Position *p, int side) {
    int k=side==WHITE?WK:BK;
    for(int s=0;s<128;s++) if(on_board(s)&&p->b[s]==k) return s;
    return -1;
}

static int attacked(const Position *p, int sq, int by) {
    int pawn=by==WHITE?WP:BP;
    int pawn_step=by==WHITE?16:-16;
    int a=sq-pawn_step-1, b=sq-pawn_step+1;
    if(on_board(a)&&p->b[a]==pawn) return 1;
    if(on_board(b)&&p->b[b]==pawn) return 1;

    int knight=by==WHITE?WN:BN;
    for(int i=0;i<8;i++) {
        int t=sq+knight_dirs[i];
        if(on_board(t)&&p->b[t]==knight) return 1;
    }

    int king=by==WHITE?WK:BK;
    for(int i=0;i<8;i++) {
        int t=sq+king_dirs[i];
        if(on_board(t)&&p->b[t]==king) return 1;
    }

    for(int i=0;i<4;i++) {
        int t=sq+bishop_dirs[i], first=1;
        while(on_board(t)) {
            int pc=p->b[t];
            if(pc) {
                if(color_of(pc)==by &&
                   (pc==(by==WHITE?WB:BB) || pc==(by==WHITE?WQ:BQ))) return 1;
                break;
            }
            t+=bishop_dirs[i]; first=0;
            (void)first;
        }
        t=sq+rook_dirs[i];
        while(on_board(t)) {
            int pc=p->b[t];
            if(pc) {
                if(color_of(pc)==by &&
                   (pc==(by==WHITE?WR:BR) || pc==(by==WHITE?WQ:BQ))) return 1;
                break;
            }
            t+=rook_dirs[i];
        }
    }
    return 0;
}
static int in_check(const Position *p, int side) {
    int k=find_king(p,side);
    return k<0 || attacked(p,k,side^1);
}

static void add_move(Move *list, int *n, int from, int to, int promo, int flags) {
    if(*n>=MAX_MOVES) return;
    list[*n]=(Move){from,to,promo,flags};
    (*n)++;
}
static void add_pawn_move(Move *list,int *n,int from,int to,int flags,int side) {
    if(rank_of(to)==(side==WHITE?7:0)) {
        int q=side==WHITE?WQ:BQ, r=side==WHITE?WR:BR;
        int b=side==WHITE?WB:BB, kn=side==WHITE?WN:BN;
        add_move(list,n,from,to,q,flags|PROMO);
        add_move(list,n,from,to,r,flags|PROMO);
        add_move(list,n,from,to,b,flags|PROMO);
        add_move(list,n,from,to,kn,flags|PROMO);
    } else add_move(list,n,from,to,0,flags);
}
static int generate_pseudo(const Position *p, Move *list) {
    int n=0, side=p->side;
    for(int from=0;from<128;from++) {
        if(!on_board(from)) { from+=7; continue; }
        int pc=p->b[from];
        if(!pc || color_of(pc)!=side) continue;

        if(pc==WP || pc==BP) {
            int step=side==WHITE?16:-16;
            int start_rank=side==WHITE?1:6;
            int to=from+step;
            if(on_board(to)&&p->b[to]==EMPTY) {
                add_pawn_move(list,&n,from,to,QUIET,side);
                int two=from+2*step;
                if(rank_of(from)==start_rank&&p->b[two]==EMPTY)
                    add_move(list,&n,from,two,0,QUIET);
            }
            int caps[2]={from+step-1,from+step+1};
            for(int j=0;j<2;j++) {
                to=caps[j];
                if(!on_board(to)) continue;
                if(p->b[to]&&color_of(p->b[to])!=(side))
                    add_pawn_move(list,&n,from,to,CAPTURE,side);
                else if(to==p->ep)
                    add_move(list,&n,from,to,0,EP);
            }
        } else if(pc==WN || pc==BN) {
            for(int j=0;j<8;j++) {
                int to=from+knight_dirs[j];
                if(on_board(to)&&color_of(p->b[to])!=side)
                    add_move(list,&n,from,to,p->b[to]?0:0,p->b[to]?CAPTURE:QUIET);
            }
        } else if(pc==WK || pc==BK) {
            for(int j=0;j<8;j++) {
                int to=from+king_dirs[j];
                if(on_board(to)&&color_of(p->b[to])!=side)
                    add_move(list,&n,from,to,0,p->b[to]?CAPTURE:QUIET);
            }
            if(side==WHITE && from==4 && !in_check(p,WHITE)) {
                if((p->castle&1)&&p->b[5]==EMPTY&&p->b[6]==EMPTY&&p->b[7]==WR&&
                   !attacked(p,5,BLACK)&&!attacked(p,6,BLACK))
                    add_move(list,&n,4,6,0,CASTLE);
                if((p->castle&2)&&p->b[1]==EMPTY&&p->b[2]==EMPTY&&p->b[3]==EMPTY&&p->b[0]==WR&&
                   !attacked(p,3,BLACK)&&!attacked(p,2,BLACK))
                    add_move(list,&n,4,2,0,CASTLE);
            }
            if(side==BLACK && from==116 && !in_check(p,BLACK)) {
                if((p->castle&4)&&p->b[117]==EMPTY&&p->b[118]==EMPTY&&p->b[119]==BR&&
                   !attacked(p,117,WHITE)&&!attacked(p,118,WHITE))
                    add_move(list,&n,116,118,0,CASTLE);
                if((p->castle&8)&&p->b[113]==EMPTY&&p->b[114]==EMPTY&&p->b[115]==EMPTY&&p->b[112]==BR&&
                   !attacked(p,115,WHITE)&&!attacked(p,114,WHITE))
                    add_move(list,&n,116,114,0,CASTLE);
            }
        } else {
            const int *dirs=NULL; int count=0, sliding=1;
            if(pc==WB||pc==BB) { dirs=bishop_dirs; count=4; }
            if(pc==WR||pc==BR) { dirs=rook_dirs; count=4; }
            if(pc==WQ||pc==BQ) { dirs=king_dirs; count=8; }
            for(int j=0;j<count;j++) {
                int to=from+dirs[j];
                while(on_board(to)) {
                    if(color_of(p->b[to])==side) break;
                    add_move(list,&n,from,to,0,p->b[to]?CAPTURE:QUIET);
                    if(p->b[to]) break;
                    to+=dirs[j];
                }
            }
            (void)sliding;
        }
    }
    return n;
}

static void make_move(Position *p, Move m) {
    int pc=p->b[m.from], captured=p->b[m.to], side=p->side;
    p->b[m.from]=EMPTY;
    p->b[m.to]=m.promo?m.promo:pc;
    if(m.flags&EP) p->b[m.to+(side==WHITE?-16:16)]=EMPTY;
    if(m.flags&CASTLE) {
        if(m.to==6) { p->b[5]=WR; p->b[7]=EMPTY; }
        if(m.to==2) { p->b[3]=WR; p->b[0]=EMPTY; }
        if(m.to==118) { p->b[117]=BR; p->b[119]=EMPTY; }
        if(m.to==114) { p->b[115]=BR; p->b[112]=EMPTY; }
    }
    if(pc==WK) p->castle&=~3;
    if(pc==BK) p->castle&=~12;
    if(m.from==0||m.to==0) p->castle&=~2;
    if(m.from==7||m.to==7) p->castle&=~1;
    if(m.from==112||m.to==112) p->castle&=~8;
    if(m.from==119||m.to==119) p->castle&=~4;
    p->ep=-1;
    if((pc==WP||pc==BP)&&abs(m.to-m.from)==32)
        p->ep=(m.to+m.from)/2;
    if(pc==WP||pc==BP||captured||m.flags&EP) p->halfmove=0;
    else p->halfmove++;
    if(side==BLACK) p->fullmove++;
    p->side^=1;
}
static int generate_legal(const Position *p, Move *out) {
    Move pseudo[MAX_MOVES]; int n=generate_pseudo(p,pseudo), legal_n=0;
    for(int i=0;i<n;i++) {
        Position q=*p; make_move(&q,pseudo[i]);
        if(!in_check(&q,p->side)) out[legal_n++]=pseudo[i];
    }
    return legal_n;
}
static int parse_uci_move(const Position *p,const char *s,Move *out) {
    if(strlen(s)<4) return 0;
    int from=square_from_text(s), to=square_from_text(s+2);
    if(from<0||to<0) return 0;
    char pr=strlen(s)>=5?(char)tolower((unsigned char)s[4]):0;
    Move list[MAX_MOVES]; int n=generate_legal(p,list);
    for(int i=0;i<n;i++) {
        if(list[i].from==from&&list[i].to==to) {
            if(list[i].promo) {
                if(promo_char(list[i].promo)==pr) { *out=list[i]; return 1; }
            } else if(!pr) { *out=list[i]; return 1; }
        }
    }
    return 0;
}

static int piece_value(int pc) {
    switch(pc) {
        case WP:case BP:return 100;
        case WN:case BN:return 320;
        case WB:case BB:return 335;
        case WR:case BR:return 500;
        case WQ:case BQ:return 900;
        default:return 0;
    }
}
static int evaluate(const Position *p) {
    int score=0;
    for(int s=0;s<128;s++) if(on_board(s)) {
        int pc=p->b[s]; if(!pc) continue;
        int val=piece_value(pc), f=file_of(s), r=rank_of(s);
        int center=6-(abs(2*f-7)+abs(2*r-7))/2;
        int positional=0;
        if(pc==WN||pc==BN) positional=center*5;
        if(pc==WB||pc==BB) positional=center*3;
        if(pc==WP) positional=r*5 + (f>=2&&f<=5?4:0);
        if(pc==BP) positional=(7-r)*5 + (f>=2&&f<=5?4:0);
        score+=(color_of(pc)==WHITE?1:-1)*(val+positional);
    }
    return p->side==WHITE?score:-score;
}
static int move_order_score(const Position *p,Move m) {
    int victim=p->b[m.to], attacker=p->b[m.from], s=0;
    if(victim) s+=10000+piece_value(victim)-piece_value(attacker)/10;
    if(m.flags&EP) s+=10000;
    if(m.promo) s+=8000+piece_value(m.promo);
    return s;
}
static void sort_moves(const Position *p,Move *m,int n) {
    for(int i=0;i<n;i++) {
        int best=i, bs=move_order_score(p,m[i]);
        for(int j=i+1;j<n;j++) {
            int sc=move_order_score(p,m[j]);
            if(sc>bs) {best=j;bs=sc;}
        }
        if(best!=i) {Move t=m[i];m[i]=m[best];m[best]=t;}
    }
}
static int quiescence(Position *p,int alpha,int beta,int ply) {
    if(stop_search) return evaluate(p);
    nodes++;
    int checked_now=in_check(p,p->side);
    int stand=evaluate(p);
    if(!checked_now) {
        if(stand>=beta) return beta;
        if(stand>alpha) alpha=stand;
        if(ply>=8) return alpha;
    }
    Move all[MAX_MOVES]; int n=generate_legal(p,all);
    if(n==0) return checked_now ? -MATE+ply : alpha;
    sort_moves(p,all,n);
    for(int i=0;i<n;i++) {
        Move m=all[i];
        if(!checked_now && !p->b[m.to]&&!(m.flags&EP)&&!m.promo) continue;
        Position q=*p; make_move(&q,m);
        int score=-quiescence(&q,-beta,-alpha,ply+1);
        if(score>=beta) return beta;
        if(score>alpha) alpha=score;
    }
    return alpha;
}
static int search(Position *p,int depth,int alpha,int beta,int ply) {
    if(stop_search) return evaluate(p);
    nodes++;
    if(depth<=0) return quiescence(p,alpha,beta,0);
    Move moves[MAX_MOVES]; int n=generate_legal(p,moves);
    if(n==0) return in_check(p,p->side)?-MATE+ply:0;
    if(p->halfmove>=100) return 0;
    sort_moves(p,moves,n);
    int best=-INF;
    for(int i=0;i<n;i++) {
        Position q=*p; make_move(&q,moves[i]);
        int score=-search(&q,depth-1,-beta,-alpha,ply+1);
        if(score>best) best=score;
        if(score>alpha) alpha=score;
        if(alpha>=beta) break;
        if(stop_search) break;
    }
    return best;
}
static Move choose_best(Position *p,int depth) {
    Move legal[MAX_MOVES], best={-1,-1,0,0};
    int n=generate_legal(p,legal), best_score=-INF;
    if(!n) return best;
    sort_moves(p,legal,n);
    for(int i=0;i<n;i++) {
        Position q=*p; make_move(&q,legal[i]);
        int score=-search(&q,depth-1,-INF,INF,1);
        if(score>best_score) {best_score=score;best=legal[i];}
        if(stop_search) break;
    }
    return best;
}
static void print_uci_move(Move m) {
    char a[3],b[3]; square_to_text(m.from,a); square_to_text(m.to,b);
    printf("%s%s",a,b);
    if(m.promo) printf("%c",promo_char(m.promo));
}
static void set_start(Position *p) {
    const char *fen="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    memset(p,0,sizeof(*p)); p->ep=-1;
    char copy[256]; snprintf(copy,sizeof(copy),"%s",fen);
    char *save=NULL, *board=strtok_r(copy," ",&save);
    char *turn=strtok_r(NULL," ",&save), *castle=strtok_r(NULL," ",&save);
    char *ep=strtok_r(NULL," ",&save), *half=strtok_r(NULL," ",&save), *full=strtok_r(NULL," ",&save);
    int rank=7,file=0;
    for(const char *c=board;*c;c++) {
        if(*c=='/') {rank--;file=0;}
        else if(isdigit((unsigned char)*c)) file+=*c-'0';
        else {p->b[rank*16+file]=piece_from_char(*c);file++;}
    }
    p->side=turn[0]=='w'?WHITE:BLACK;
    p->castle=0;
    if(strchr(castle,'K'))p->castle|=1;
    if(strchr(castle,'Q'))p->castle|=2;
    if(strchr(castle,'k'))p->castle|=4;
    if(strchr(castle,'q'))p->castle|=8;
    p->ep=strcmp(ep,"-")?square_from_text(ep):-1;
    p->halfmove=atoi(half); p->fullmove=atoi(full);
}
static int load_fen(Position *p,const char *fen) {
    char copy[512]; snprintf(copy,sizeof(copy),"%s",fen);
    char *save=NULL;
    char *board=strtok_r(copy," ",&save), *turn=strtok_r(NULL," ",&save);
    char *castle=strtok_r(NULL," ",&save), *ep=strtok_r(NULL," ",&save);
    char *half=strtok_r(NULL," ",&save), *full=strtok_r(NULL," ",&save);
    if(!board||!turn||!castle||!ep||!half||!full) return 0;
    memset(p,0,sizeof(*p)); p->ep=-1;
    int rank=7,file=0, wk=0,bk=0;
    for(const char *c=board;*c;c++) {
        if(*c=='/') {if(file!=8||rank==0)return 0;rank--;file=0;}
        else if(isdigit((unsigned char)*c)) {file+=*c-'0';if(file>8)return 0;}
        else {
            int pc=piece_from_char(*c);
            if(!pc||file>=8)return 0;
            p->b[rank*16+file++]=pc;
            if(pc==WK) wk++;
            if(pc==BK) bk++;
        }
    }
    if(rank!=0||file!=8||wk!=1||bk!=1) return 0;
    if(strcmp(turn,"w")&&strcmp(turn,"b")) return 0;
    p->side=turn[0]=='w'?WHITE:BLACK;
    p->castle=0;
    if(strcmp(castle,"-")) {
        if(strchr(castle,'K'))p->castle|=1;
        if(strchr(castle,'Q'))p->castle|=2;
        if(strchr(castle,'k'))p->castle|=4;
        if(strchr(castle,'q'))p->castle|=8;
    }
    p->ep=strcmp(ep,"-")?square_from_text(ep):-1;
    if(strcmp(ep,"-")&&p->ep<0)return 0;
    p->halfmove=atoi(half);p->fullmove=atoi(full);
    return 1;
}
static int skill_depth(void) {
    if(skill_level==0)return 2;
    if(skill_level==1)return 4;
    return 6;
}

static unsigned long long perft(Position *p, int depth) {
    if(depth<=0) return 1ULL;
    Move moves[MAX_MOVES];
    int n=generate_legal(p,moves);
    if(depth==1) return (unsigned long long)n;
    unsigned long long total=0;
    for(int i=0;i<n;i++) {
        Position q=*p;
        make_move(&q,moves[i]);
        total+=perft(&q,depth-1);
    }
    return total;
}

static void uci_loop(void) {
    Position pos; set_start(&pos);
    char line[2048];
    while(fgets(line,sizeof(line),stdin)) {
        char *cmd=line;
        while(isspace((unsigned char)*cmd))cmd++;
        if(!strncmp(cmd,"uci",3)) {
            puts("id name LetterPunch Punch 1 Pocker");
            puts("id author LetterPunch");
            puts("option name Skill Level type spin default 2 min 0 max 2");
            puts("uciok"); fflush(stdout);
        } else if(!strncmp(cmd,"isready",7)) {
            puts("readyok"); fflush(stdout);
        } else if(!strncmp(cmd,"ucinewgame",10)) {
            set_start(&pos);
        } else if(!strncmp(cmd,"setoption",9)) {
            char *v=strstr(cmd,"value");
            if(v) { int x=atoi(v+5); if(x<0)x=0;if(x>2)x=2;skill_level=x; }
        } else if(!strncmp(cmd,"position",8)) {
            char *p=cmd+8; while(isspace((unsigned char)*p))p++;
            if(!strncmp(p,"startpos",8)) {set_start(&pos);p+=8;}
            else if(!strncmp(p,"fen ",4)) {
                p+=4; char *moves=strstr(p," moves ");
                char fen[512];
                if(moves) {size_t len=(size_t)(moves-p);if(len>=sizeof(fen))len=sizeof(fen)-1;memcpy(fen,p,len);fen[len]='\0';p=moves+7;}
                else {snprintf(fen,sizeof(fen),"%s",p);p=fen+strlen(fen);}
                char *nl=strchr(fen,'\n');if(nl)*nl='\0';
                if(!load_fen(&pos,fen)) {set_start(&pos);p="";}
            }
            char *mv=strstr(p,"moves");
            if(mv) {
                mv+=5; char *tok=strtok(mv," \r\n");
                while(tok) {Move m;if(parse_uci_move(&pos,tok,&m))make_move(&pos,m);tok=strtok(NULL," \r\n");}
            }
        } else if(!strncmp(cmd,"moves",5)) {
            Move ms[MAX_MOVES]; int count=generate_legal(&pos,ms);
            for(int i=0;i<count;i++) { print_uci_move(ms[i]); putchar(' '); }
            putchar('\n'); fflush(stdout);
        } else if(!strncmp(cmd,"perft",5)) {
            int depth=atoi(cmd+5);
            if(depth<0) depth=0;
            if(depth>6) depth=6;
            Position copy=pos;
            printf("perft %d nodes %llu\n",depth,perft(&copy,depth));
            fflush(stdout);
        } else if(!strncmp(cmd,"go",2)) {
            int depth=skill_depth(); char *d=strstr(cmd,"depth");
            if(d) {int x=atoi(d+5);if(x>0&&x<20)depth=x;}
            stop_search=0;nodes=0;
            Move best=choose_best(&pos,depth);
            printf("info depth %d nodes %llu\n",depth,nodes);
            printf("bestmove ");
            if(best.from<0) puts("0000");
            else {print_uci_move(best);putchar('\n');}
            fflush(stdout);
        } else if(!strncmp(cmd,"stop",4)) {
            stop_search=1;
        } else if(!strncmp(cmd,"quit",4)) break;
    }
}
int main(void) {
    uci_loop();
    return 0;
}
