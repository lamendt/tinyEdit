//Author: Levi Amendt levi.amendt@gmail.com

#define BUF_SIZE    262144
#define INPUT_BUF   16
#define MAX_LINES   256

#define TCGETS      0x5401
#define TCSETS      0x5402
#define TERMSIZE    0x5413

static long sys3(int num, long p1, long p2, long p3);
static void truncate();
static long ioctl(int op, void* p);
static void render();
static void prints(char* str);
static void exit();
static void getTermSize();
static void printn(int num);
static void rawToggle();
static void cursL();
static void cursR();
static char strcmp(char* s1, char* s2);
static void setCurs();

#define write(str,len,fd)       sys3(1,(long)fd,(long)str,(long)len)
#define read(buf,len,fd)        sys3(0,(long)fd,(long)buf,(long)len)
#define open(path)              sys3(2,(long)path,0x42,420)
#define seek(pos,whence)        sys3(8,(long)file,(long)pos,(long)whence)

char inbuf[INPUT_BUF];
char *arg;
short curX = 1, curY = 1;
char buf[BUF_SIZE];
int bufI = 5;
int topI = 5;
int size;
short lineLens[MAX_LINES];
int file;
unsigned int termios[15];
unsigned short ws[4];

    __attribute__((section(".text.startup"), naked, noreturn))
void _start(void) {
    asm volatile(
        "mov 16(%%rsp), %%rax\n\t" // rax = rsp + 16 = argv[1]
        "mov %%rax, %0\n\t"                 // argv[1] = rax
        "call main\n\t"
        : "=m"(arg)
    );
    __builtin_unreachable();
}

    __attribute__((noreturn))
void main(void) {
    prints("\x1b[?1049h\x1b[2J\x1b[H"); //go to alternate buffer, clear screen, and put cursor top left
    file = open(arg);
    read(buf, BUF_SIZE, file);
    size = seek(0, 2);
    rawToggle();
    render();
    while (inbuf[0] != '\x11') {
        setCurs();
        read(inbuf,INPUT_BUF,0);
        short x = curX;
        short y = curY;
        int top = topI;
        if(strcmp("\x1b[D", inbuf)) {
            cursL();
        }
        else if(strcmp("\x1b[C", inbuf)) {
            cursR();
        }
        else if(strcmp("\x1b[A", inbuf)) {
            while (bufI != 0 && curY == y && top == topI)
                cursL();
        }
        else if(strcmp("\x1b[B", inbuf)) {
            while (bufI != size && curY == y && top == topI)
                cursR();
        }
        else if(inbuf[0] == '\x13') {
            seek(0, 0);
            write(buf,size,file);
            truncate();
        }
        else if(inbuf[0] == '\x7f') {
            cursL();
            size--;
            for (int i = bufI; i < size; i++) {
                buf[i] = buf[i + 1];
            }
            buf[size] = '\0';
            render();
        }
        else if (inbuf[0] > 0x20) {
            size++;
            for (int i = size; i > bufI; i--) {
                buf[i] = buf[i - 1];
            }
            buf[bufI] = inbuf[0];
            render();
            cursR();
        }
    }

    rawToggle();
    prints("\x1b[?1049l"); //restore buffer
    exit();
    __builtin_unreachable();
}

void putc(char c) {

}

void prints(char* str) {
    char len = 0;
    for (; str[len] != '\0'; len++);
    write(str, len, 1);
    return;
}

void printn(int num) {
    if (num < 0) {
        prints("-");
        num = -num;
    }
    char i = 11;
    char str[12];
    do {
        str[i--] = num % 10 + '0';
        num /= 10;
    } while (num);
    write(str + i + 1, 11 - i, 1);
    return;
}

void rawToggle() {
    ioctl(TCGETS,termios);
    termios[3] ^= 0xb;
    termios[0] ^= 0x400;
    ioctl(TCSETS,termios);
}

void getTermSize() {
    ioctl(TERMSIZE,ws);
}

/*void moveCurs(char dir) {
    if ((dir == 1 && bufI == size) || (dir == -1 && bufI)) 
}*/

void cursL() {
    if (bufI != 0) {
        if (curX != 1) {
            curX--;
        }
        else {
            if (curY == 1) {
                char* c = &buf[bufI - 1];
                do {
                    c--;
                } while (*c != '\n' && c >= buf);
                topI -= (&buf[bufI] - c) - 1; //% ws[1] - 1;
                render();
            }
            else {
                curY--;
            }
            curX = lineLens[curY];
            
        }
        bufI--;
    }
}

void cursR() {
    if (bufI != size) {
        if (curX != lineLens[curY]) {
            curX++;
        }
        else {
            if (curY == ws[0]) {
                topI += lineLens[1];
                render();
            }
            else {
                curY++;
            }
            curX = 1;
        }
        bufI++;
    }
}

void render() {
    getTermSize();
    prints("\x1b[2J\x1b[H");
    short y = 1;
    char *c = &buf[topI];
    while (y <= ws[0] && *c != '\0') {
        short x = 1;
        while (x < ws[1] && *c != '\0') {
            if (*c == '\n') {
                if (y >= ws[0]) {
                    break;
                }
                write(c,1,1);
                c++;
                break;
            }
            write(c,1,1);
            x++;
            c++;
        };
        lineLens[y] = x;
        y++;
    }
}

char strcmp(char* str1, char* str2) {
    short i = 0;
    while (str1[i] == str2[i] && str1[i] != '\0') {
        i++;
    }
    if (str1[i] == '\0') return 1;
    return 0;
}

void setCurs() {
    prints("\x1b[");
    printn(curY);
    prints(";");
    printn(curX);
    prints("H");
}

long sys3(int num, long p1, long p2, long p3) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(num), "D"(p1), "S"(p2), "d"(p3): "rcx", "r11", "memory");
    return n;
}

long ioctl(int op, void* p) {
    long n;
    register long r10 asm("r10") = 0;
    register long r8 asm("r8") = 0;
    register long r9 asm("r9") = 0;
    asm volatile("syscall": "=a"(n): "a"(16), "D"(0), "S"(op), "d"(p), "r"(r10),"r"(r8),"r"(r9): "rcx", "r11", "memory");
    return n;
}

void truncate() {
    long n;
    asm volatile("syscall": "=a"(n): "a"(77), "D"(file), "S"(size): "rcx", "r11", "memory");
    return;
}

void exit() {
    asm volatile("syscall": : "a"(60), "D"(0): "rcx", "r11");
    return;
}