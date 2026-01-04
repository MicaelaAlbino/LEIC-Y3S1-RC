// Write to serial port in non-canonical mode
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

#include <unistd.h>
#include <signal.h>
#include <stdio.h>

#define FLAG 0x7e
#define SET 0x03
#define UA 0x07
#define ASSAR 0x03 // frames sent by the Sender or answers from the ReceiveR
#define ASRAS 0x01 // Frames sent by the Receiver or answers from the Sender

#define FALSE 0
#define TRUE 1

// Baudrate settings are defined in <asm/termbits.h>, which is
// included by <termios.h>
#define BAUDRATE B38400
#define _POSIX_SOURCE 1 // POSIX compliant source

#define FALSE 0
#define TRUE 1

#define BUF_SIZE 5

volatile int STOP = FALSE;

int alarmEnabled = FALSE;
int alarmCount = 0;

// Alarm function handler
void alarmHandler(int signal)
{
    alarmEnabled = FALSE;
    alarmCount++;

    printf("Alarm #%d\n", alarmCount);
}


int received_UA (int fd){
    unsigned char buf[BUF_SIZE + 1] = {0};
	int bytes = read(fd, buf, BUF_SIZE);
	if (bytes > 0) {
		printf("var = 0x%02X\n", (unsigned int) (buf[0] & 0xff));
		printf("var = 0x%02X\n", (unsigned int) (buf[1] & 0xff));
		printf("var = 0x%02X\n", (unsigned int) (buf[2] & 0xff));
		printf("var = 0x%02X\n", (unsigned int) (buf[3] & 0xff));
		printf("var = 0x%02X\n", (unsigned int) (buf[4] & 0xff));
        
        if(buf[0] == FLAG && buf[1] == ASSAR && buf[2] == UA && buf[3] == 0x04 && buf[4] == FLAG){
            printf("UA received\n");
            return 0;
        }
	}
    
    return 1;
}
int send_SET (int fd){
	// Create string to send
    
    unsigned char buf[BUF_SIZE + 1] = {0};

    buf[0] = 0x7e;
    buf[1] = 0x03;
    buf[2] = 0x03;
    buf[3] = 0;
    buf[4] = 0x7e;
    
    int bytes = write(fd, buf, BUF_SIZE);
    printf("%d bytes written\n", bytes);
    
    return 0;
    
    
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

    // Open serial port device for reading and writing, and not as controlling tty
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
	// unsigned char buf[BUF_SIZE + 1] = {0};

    // Set alarm function handler
    (void)signal(SIGALRM, alarmHandler);

    while (alarmCount < 4)
    {
        if (alarmEnabled == FALSE)
        {
			if (send_SET(fd)){ exit(-1);};
            alarm(2); // Set alarm to be triggered in 3s
            alarmEnabled = TRUE;
        }
        if (!received_UA(fd)){
                    alarmCount = 0;
					break;
		}
    }

    if (alarmCount == 4) printf("No ACK received");
    else {
        printf("\n ACK recieved");
    }

    // Restore the old port settings
    if (tcsetattr(fd, TCSANOW, &oldtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }

    close(fd);

    return 0;
}
