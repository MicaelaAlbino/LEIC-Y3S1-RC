
// Link layer protocol implementation

#include "link_layer.h"
#include "serial_port.h"
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// MISC
#define _POSIX_SOURCE 1 // POSIX compliant source

// Frames
#define FLAG 0x7e
#define ESC 0x7d

// A field
#define TC 0x03 // Transmitter command
#define RR 0x03 // Receiver replie
#define TR 0x01 // Transmitter replie
#define RC 0x01 // Receiver command

// S/U frames
#define SU_FRAME_SIZE 5

//States for S/U frame received
#define START 1
#define FLAG_RCV 2
#define A_RCV 3
#define C_RCV 4
#define BCC_OK 5
#define STOP_S 6
#define DATA_PACKET 7
#define ESC_FOUND 8

// C field
#define SET 0x03
#define UA 0x07
#define RR0 0xaa
#define RR1 0xab
#define REJ0 0x54
#define REJ1 0x55
#define DISC 0x0b

// I frames

// DESTUFFING
#define FLAGSTUF 0x5e
#define ESCSTUF 0x5d

// C field
#define I0 0x00 // Information frame 0
#define I1 0x80 // Information frame 1

// ALARM RELATED

#define FALSE 0
#define TRUE 1
//volatile int STOP = FALSE;


// Statistics

int n_frames = 0;
int n_retries = 0;
int n_timeouts = 0;

extern int fd;
int n_retransmissions;
int timeout;
LinkLayerRole role;
int alarmEnabled = FALSE;
int alarmCount = 0;

// Alarm function handler
void alarmHandler(int signal){
    alarmEnabled = FALSE;
    alarmCount++;
    n_timeouts++;
    printf("Alarm #%d\n", alarmCount);
}

// LLOPEN

int sendSorUFrame(const unsigned char a_field, const unsigned char c_field){
    unsigned char frame_buffer[SU_FRAME_SIZE];
    frame_buffer[0] = FLAG;
    frame_buffer[1] = a_field;
    frame_buffer[2] = c_field;
    frame_buffer[3] = a_field ^ c_field;
    frame_buffer[4] = FLAG;
    int bytes = write(fd, frame_buffer, SU_FRAME_SIZE);
    if (bytes < 5) { return -1;}  
    return bytes;

}


void receivedSorUFrame(unsigned char a_field, unsigned char c_field ){
    int state = START;
    unsigned char frame_field[1];
    unsigned char b, a, c;
    while (state != STOP_S){
        if (read(fd, frame_field, 1) > 0) {
            switch (state){
                case START:
                    b = frame_field[0];
                    if (b == FLAG){
                        state = FLAG_RCV;
                        break;
                    }
                    
                case FLAG_RCV:
                    b = frame_field[0];
                    if (b == a_field){
                        a = b;
                        state = A_RCV;
                        break;
                    }
                    else if (b !=FLAG){
                        state = START;
                        break;
                    }
                case A_RCV:
                    b = frame_field[0];
                    if (b == c_field) {
                        state = C_RCV;
                        c = b;
                        break;
                    }
                    else if (b == FLAG){
                        state = FLAG_RCV;
                        break;
                    }
                    state = START;
                    break;
                case C_RCV:
                    b = frame_field[0];
                    if (b == (a ^ c)) {
                        state = BCC_OK;
                        break;
                    }
                    else if (b == FLAG){
                        state = FLAG_RCV;
                        break;
                    }
                    state = START;
                    break;
                case BCC_OK:
                    b = frame_field[0];
                    if (b == FLAG){
                        state = STOP_S;
                        break;
                    }
                    state = START;
                    break;
            }
        }
    }

}



void receivedSorUFrameT(int *state, int a_field, int c_field){
    unsigned char frame_field[1];
    unsigned char b, a, c;
    while (*state != STOP_S && alarmEnabled == TRUE){
        int test = read(fd, frame_field, 1);
        if (test <= 0) {continue;}
        switch (*state){
            case START:
                b = frame_field[0];
                if (b == FLAG){
                    *state = FLAG_RCV;
                    break;
                }
                
            case FLAG_RCV:                
                b = frame_field[0];
                if (b == a_field){
                    a = b;
                    *state = A_RCV;
                    break;
                }
                else if (b !=FLAG){
                    *state = START;
                    break;
                }
            case A_RCV:
                b = frame_field[0];
                if (b == c_field) {
                    *state = C_RCV;
                    c = b;
                    break;
                }
                else if (b == FLAG){
                    *state = FLAG_RCV;
                    break;
                }
                *state = START;
                break;
            case C_RCV:
                b = frame_field[0];
                if (b == (a ^ c)) {
                    *state = BCC_OK;
                    break;
                }
                else if (b == FLAG){
                    *state = FLAG_RCV;
                    break;
                }
                *state = START;
                break;
            case BCC_OK:
                b = frame_field[0];
                if (b == FLAG){
                    *state = STOP_S;
                    break;
                }
                *state = START;
                break;
        }
    }

}

int llopen(LinkLayer connectionParameters){
    fd = openSerialPort(connectionParameters.serialPort,connectionParameters.baudRate);
    n_retransmissions = connectionParameters.nRetransmissions;
    timeout = connectionParameters.timeout;
    role = connectionParameters.role;
    
    if (fd < 0 ) return -1;
    (void)signal(SIGALRM, alarmHandler);
    // RECEIVER
    if (role == LlRx){
        receivedSorUFrame(TC, SET);
        printf("Rx: SET Frame recived\nRx: Sending UA\n");
        if (sendSorUFrame(RR, UA) == -1){ return -1; }  
    }

    // TRANSMITTER
    else { 
        int state = START;
        while (alarmCount <  n_retransmissions ){
            if (alarmEnabled == FALSE){
                printf("Tx: Sending SET Frame\n");
                if (sendSorUFrame(TC, SET) == -1){ return -1;};
                alarm(timeout); 
                alarmEnabled = TRUE;
                
            }
            
            else {
                receivedSorUFrameT(&state, RR, UA);
                if (state == STOP_S){
                    printf("Tx: UA Received");
                        alarm(0);
                        alarmCount = 0;
                        break;
                }
            }
            
        }
        if (alarmCount >= n_retransmissions){return -1;}
        
    }

    return 0;
}

// LLWRITE
void receivedRRFrameT(int *state, unsigned char a_field, unsigned char * c_field){
    unsigned char frame_field[1];
    unsigned char b,c;
    while (*state != STOP_S && alarmEnabled == TRUE){
        read(fd, frame_field, 1);
        switch (*state){
            case START:
                b = frame_field[0];
                if (b == FLAG){
                    *state = FLAG_RCV;
                    break;
                }
                
            case FLAG_RCV:                
                b = frame_field[0];
                if (b == a_field){
                    *state = A_RCV;
                    break;
                }
                else if (b !=FLAG){
                    *state = START;
                    break;
                }
            case A_RCV:
                b = frame_field[0];
                if (b == RR1 || b == RR0 || b == REJ1 || b == REJ0) {
                    *state = C_RCV;
                    c = b;
                    break;
                }
                else if (b == FLAG){
                    *state = FLAG_RCV;
                    break;
                }
                *state = START;
                break;
            case C_RCV:
                b = frame_field[0];
                if (b == (a_field ^ c)) {
                    *state = BCC_OK;
                    break;
                }
                else if (b == FLAG){
                    *state = FLAG_RCV;
                    break;
                }
                *state = START;
                break;
            case BCC_OK:
                b = frame_field[0];
                if (b == FLAG){
                    *c_field = c;
                    *state = STOP_S;

                    break;
                }
                *state = START;
                break;
        }
    }
}


int info_frame_tx = 0;

int llwrite(const unsigned char *buf, int bufSize){
    unsigned char * data_frame = (unsigned char *) malloc (bufSize + 6);
    data_frame[0] = FLAG;
    data_frame[1] = TC;
    data_frame[2] = (info_frame_tx == 0) ? I0 : I1;
    data_frame[3] = data_frame[1] ^ data_frame[2];
    memcpy(data_frame + 4, buf, bufSize - 4);
    unsigned char BCC2 = buf[0];
    for (int i = 1; i < bufSize; i++){
        BCC2 = BCC2 ^ buf[i];
    }
    int data_location = 4;
    int frame_size = bufSize + 6;

    for(int i = 0; i < bufSize; i++){                 // BYTE STUFFING
        if(buf[i] == FLAG || buf[i] == ESC){
            data_frame = realloc(data_frame, ++frame_size);
            data_frame[data_location++] = ESC;
            data_frame[data_location++] = buf[i] ^ 0x20;
        }
        else{
            data_frame[data_location++] = buf[i];
        }
        
    }
    if (BCC2 == ESC || BCC2 == FLAG){
        data_frame = realloc(data_frame, ++frame_size);
        data_frame[data_location++] = ESC;
        data_frame[data_location++] = BCC2 ^ 0x20;
    }
    else {data_frame[data_location++] = BCC2;}
    data_frame[data_location++] = FLAG;
    int succ = 0;
    int rejections = 0;
    alarmCount = 0;
    int state = START;
    while (alarmCount + rejections < n_retransmissions){ 
        succ = 0;
        printf("Tx: Sending I Frame\n");
        write(fd, data_frame, data_location); 
        alarm(timeout);
        state = START;
        while(!succ && alarmEnabled == TRUE){
            unsigned char response;
            receivedRRFrameT(&state, RR, &response);
            printf("Tx: Responsa received 0x%x\n", response);
            if(response == 0) continue;
            if(response == REJ0 || response == REJ1){
                printf("I frame rejected\n");
                alarm(0);
                rejections++;
                n_retries++;
                state = START;
                break;
            }
            if((response == RR0 && info_frame_tx == 1) || (response == RR1 && info_frame_tx == 0)){
                printf("I frame accepted\n");
                succ = 1;
                alarm(0);
                alarmCount = 0;
                info_frame_tx = (info_frame_tx == 0) ? 1 : 0;
            }

        }
        if(succ){n_frames++;break;} 
    }
    
    free(data_frame);

    if(succ) return 0;

    return -1;
}

// LLREAD

int info_frame_rx = 0;

int llread(unsigned char *packet){
    int state = START;
    unsigned char frame_field[1];
    unsigned char b, a, c;
    int i = 0; 
    while (state != STOP_S){
        read(fd, frame_field, 1);
        switch (state){
            case START:                
                b = frame_field[0];
                if (b == FLAG){
                    state = FLAG_RCV;
                    break;
                }
                
            case FLAG_RCV:                
                b = frame_field[0];
                if (b == TC){
                    a = b;
                    state = A_RCV;
                    break;
                }
                else if (b !=FLAG){
                    state = START;
                    break;
                }
            case A_RCV:
                b = frame_field[0];
                if (b == I0 || b == I1) {
                    state = C_RCV;
                    c = b;
                    break;
                }
                else if (b == FLAG){
                    state = FLAG_RCV;
                    break;
                }
                state = START;
                break;
            case C_RCV:
                b = frame_field[0];

                if (b == (a ^ c) ) {
                    state = DATA_PACKET;
                    break;
                }
                else if (b == FLAG){
                    state = FLAG_RCV;
                    break;
                }
                state = START;
                break;
            case DATA_PACKET:
                
                b = frame_field[0];

                if (b == ESC){
                    state = ESC_FOUND;
                    break;
                }
                if(b == FLAG){
                    unsigned char BCC2 = packet[i-1];
                    unsigned char bcc_check = packet[0];
                    for(int j = 1; j < i-1; j++){
                        bcc_check = bcc_check ^ packet[j];
                    }
                    if(BCC2 == bcc_check){ 
                        state = STOP_S;
                        if ((c == I0 && info_frame_rx == 0 ) || (c == I1 && info_frame_rx == 1)){
                            info_frame_rx = (info_frame_rx == 0) ? 1 : 0;
                            printf("Rx: I Frame received accepted, sending RR 0x%x\n", RR0 + info_frame_rx);
                            sendSorUFrame(RR, RR0 + info_frame_rx);
                            return i-1;
                        }
                        printf("Rx: I Frame received is duplicate, sending RR 0x%x\n", RR0 + info_frame_rx);
                        sendSorUFrame(RR, RR0 + info_frame_rx);
                        return 0;

                    }
                    else{
                        printf("Rx: I Frame received rejected, sending REJ 0x%x\n", REJ0 + info_frame_rx);
                        sendSorUFrame(RR, REJ0 + info_frame_rx);
                        return 0;
                    }
                }
                else{
                    packet[i] = b;
                    i++;
                }
                break;
            case ESC_FOUND:
                b = frame_field[0];
                if(b == FLAGSTUF ){
                    packet[i] = FLAG;
                    i++;
                }
                else if (b == ESCSTUF){
                    packet[i] = ESC;
                    i++;
                }
                else{
                    return -1; 
                }
                state = DATA_PACKET;
                break;
        }
    }
    return 0;
}

// LLCLOSE

unsigned char receivedDISCorUa(){
    int state = START;
    unsigned char frame_field[1];
    unsigned char b, a, c;
    while (state != STOP_S){
        read(fd, frame_field, 1);
        switch (state){
            case START:
                b = frame_field[0];
                if (b == FLAG){
                    state = FLAG_RCV;
                    break;
                }
                
            case FLAG_RCV:
                b = frame_field[0];
                if (b == TR || b == TC){
                    a = b;
                    state = A_RCV;
                    break;
                }
                else if (b != FLAG){
                    state = START;
                    break;
                }
            case A_RCV:
                b = frame_field[0];
                if ((a == TR && b == UA) || (a == TC && b == DISC)) {
                    state = C_RCV;
                    c = b;
                    break;
                }
                else if (b == FLAG){
                    state = FLAG_RCV;
                    break;
                }
                state = START;
                break;
            case C_RCV:
                b = frame_field[0];
                if (b == (a ^ c)) {
                    state = BCC_OK;
                    break;
                }
                else if (b == FLAG){
                    state = FLAG_RCV;
                    break;
                }
                state = START;
                break;
            case BCC_OK:
                b = frame_field[0];
                if (b == FLAG){
                    state = STOP_S;
                    break;
                }
                state = START;
                break;
        }
    }
    if(a == TR && c == UA){
        return UA;
    }
    if(a == TC && c == DISC){
        return DISC;
    }
    return 0;
}

void printStatistics(){
    n_retries += n_timeouts;

    printf("\nCommunications statistics\n");
    printf("Number of frames sent : %d\n", n_frames);
    printf("Number of timeouts : %d\n",n_timeouts);
    printf("Number of retransmissions : %d\n",n_retries);

}


int llclose(int showStatistics){
    if(role == LlTx){    // TRANSMITTER
    alarmCount = 0;
    int succ = 0;
    int state = START;
    alarm(0);
        while (alarmCount < n_retransmissions){
            printf("Tx: Sending DISC Frame\n");
            if (sendSorUFrame(TC, DISC) == -1){ return -1;}
            alarm(timeout); 
            alarmEnabled = TRUE;
            while(!succ && alarmEnabled == TRUE){
                receivedSorUFrameT(&state, RC, DISC);
                    if (state == STOP_S){
                        succ = 1;
                        alarm(0);
                        alarmCount = 0;
                        printf("Tx: DISC received from Receiver\n");
                        printf("Tx: Sending UA\n");
                        sendSorUFrame(TR,UA);
                        break;
                    }
            }
            if(succ) break;
        }
        if (alarmCount >= n_retransmissions){return -1;}
    }
    else{   // RECEIVER
        int max_retransmissions = n_retransmissions;
        unsigned char msg = 0;
        while (max_retransmissions){
            
            msg = receivedDISCorUa();

            if(msg == UA) break;

            if(msg == DISC){
                printf("Rx: Received DISC from Transmitter\n");
                printf("Rx: Sending DISC\n");
                sendSorUFrame(RC, DISC);
            }
            max_retransmissions--;
        }
        if(!max_retransmissions){
           return -1;
        }
    }
    int clstat = closeSerialPort();
    if(showStatistics) printStatistics();
    return clstat;
}
