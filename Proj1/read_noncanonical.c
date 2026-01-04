// Read from serial port in non-canonical mode
//
// Modified by: Eduardo Nuno Almeida [enalmeida@fe.up.pt]

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#include <signal.h>

#define FALSE 0
#define TRUE 1

#define BAUDRATE B38400
#define _POSIX_SOURCE 1 // POSIX compliant source

#define BUF_SIZE 5

// STATES
#define START 1
#define FLAG_RCV 2
#define A_RCV 3
#define C_RCV 4
#define BCC_OK 5
#define STOP_S 6

// Baudrate settings are defined in <asm/termbits.h>, which is
// included by <termios.h>

volatile int STOP = FALSE;

int send_UA(int fd){
        unsigned char buf[BUF_SIZE + 1] = {0}; 
        //int bytes = read(fd, buf, BUF_SIZE);
        unsigned char flag = 0x7E;
        unsigned char a = 0x03;
        unsigned char c = 0x07;
        unsigned char bcc1 = a^c;

        buf[0] = flag;
        buf[1] = a;
        buf[2] = c;
        buf[3] = bcc1;
        buf[4] = flag;
        
        int bytes = write(fd, buf, BUF_SIZE);
            
        //if(bytes) printf("nao enviou");
        return bytes;


}


int main(int argc, char *argv[])
{
    // Program usage: Uses either COM1 or COM2
    const char *serialPortName = argv[1];

    if (argc < 2)
    {
        printf("Incorrect program usage\n"
               "Usage: %s <SerialPort>\n"
               "Example: %s /dev/ttyS1\n",
               argv[0],
               argv[0]);
        exit(1);
    }

    // Open serial port device for reading and writing and not as controlling tty
    // because we don't want to get killed if linenoise sends CTRL-C.
    int fd = open(serialPortName, O_RDWR | O_NOCTTY);
    if (fd < 0)
    {
        perror(serialPortName);
        exit(-1);
    }

    struct termios oldtio;
    struct termios newtio;

    // Save current port settings
    if (tcgetattr(fd, &oldtio) == -1)
    {
        perror("tcgetattr");
        exit(-1);
    }

    // Clear struct for new port settings
    memset(&newtio, 0, sizeof(newtio));

    newtio.c_cflag = BAUDRATE | CS8 | CLOCAL | CREAD;
    newtio.c_iflag = IGNPAR;
    newtio.c_oflag = 0;

    // Set input mode (non-canonical, no echo,...)
    newtio.c_lflag = 0;
    newtio.c_cc[VTIME] = 0; // Inter-character timer unused
    newtio.c_cc[VMIN] = 0;  // Blocking read until 5 chars received

    // VTIME e VMIN should be changed in order to protect with a
    // timeout the reception of the following character(s)

    // Now clean the line and activate the settings for the port
    // tcflush() discards data written to the object referred to
    // by fd but not transmitted, or data received but not read,
    // depending on the value of queue_selector:
    //   TCIFLUSH - flushes data received but not read.
    tcflush(fd, TCIOFLUSH);

    // Set new port settings
    if (tcsetattr(fd, TCSANOW, &newtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }

    printf("New termios structure set\n");
    unsigned char buf[BUF_SIZE] = {0};
    int bytes;
    unsigned char b, a, c;
    int state = START;
    while (state != STOP_S){
        switch (state){
            case START:
                bytes = read(fd, buf, 1);
                b = buf[0];
                if (b == 0x7E) {
                    state = FLAG_RCV;
                    break;
                }
            case FLAG_RCV:
                bytes = read(fd, buf, 1);
                b = buf[0];
                if (b == 0x03) {
                    state = A_RCV;
                    a = b;
                    break;
                }
                else if (b != 0x7E){
                    state = START;
                    break;
                }
                break;
                
            case A_RCV:
                bytes = read(fd, buf, 1);
                b = buf[0];
                if (b == 0x03) {
                    state = C_RCV;
                    c = b;
                    break;
                }
                else if (b == 0x7E){
                    state = FLAG_RCV;
                    break;
                }
                state = START;
                break;
            
            case C_RCV:
                bytes = read(fd, buf, 1);
                b = buf[0];
                if (b == a ^ c) {
                    state = BCC_OK;
                    break;
                }
                else if (b == 0x7E){
                    state = FLAG_RCV;
                    break;
                }
                state = START;
                break;
                
             
            case BCC_OK:
                bytes = read(fd, buf, 1);
                b = buf[0];
                if (b == 0x7E){
                    state = STOP_S;
                    break;
                }
                state = START;
                break;
                    
        }
        
    }
        
    send_UA(fd);
    /*
    // Loop for input
    unsigned char buf[BUF_SIZE + 1] = {0}; 
    while (TRUE)
    {
        int bytes = read(fd, buf, BUF_SIZE);
        if (bytes > 0) {
            unsigned char f1, f2, a, c, bcc1;
            f1 = buf[0];
            a = buf[1];
            c = buf[2];
            bcc1 = buf[3];
            f2 = buf[4];
            printf("f1 = 0x%02X\n", (unsigned int)(f1 & 0xFF));
            printf("a = 0x%02X\n", (unsigned int)(a & 0xFF));
            printf("c = 0x%02X\n", (unsigned int)(c & 0xFF));
            printf("bcc1 = 0x%02X\n", (unsigned int)(bcc1 & 0xFF));
            printf("f2 = 0x%02X\n", (unsigned int)(f2 & 0xFF));
            
            if (bcc1 == a^c ) {
                send_UA(fd);
            
            }
             STOP = TRUE;
        }
    }
    
    // The while() cycle should be changed in order to respect the specifications
    // of the protocol indicated in the Lab guide
    */
    // Restore the old port settings
    if (tcsetattr(fd, TCSANOW, &oldtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }

    close(fd);

    return 0;
}
