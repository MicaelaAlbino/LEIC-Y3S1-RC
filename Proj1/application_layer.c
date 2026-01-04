// Application layer protocol implementation
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "application_layer.h"
#include "link_layer.h"
#include <string.h>

#define TX_FILENAME_SIZE 11
unsigned char * makeControlPacket (const int control, unsigned int * packet_size, long file_length, const char * filename){
    const float n_bits_file_length = log2f((float) file_length);
    const int l1 = (int) ceilf(n_bits_file_length / 8.0);
    const int l2 = strlen( filename);
    *packet_size = 3 + l1 + 2 + l2; 
    unsigned char * c_packet = (unsigned char *) malloc (*packet_size);
    c_packet[0] = control; 
    c_packet[1] = 0; 
    c_packet[2] = l1;
    int location = 2 + l1;
    while (location > 2){
        c_packet[location] = file_length & 0xff; 
        location--; 
        file_length >>= 8; 
    } 
    c_packet[3+l1] = 1;
    c_packet[3+l1+1] = l2;
    memcpy(c_packet+3+l1+2, filename, l2);
    return c_packet;
}

unsigned char * makeDataPacket(const int sequence_num, const size_t data_field_size, unsigned char * data_field, unsigned int * packet_size ){
    *packet_size = 4 + ((unsigned int) data_field_size);
    unsigned char * d_packet = (unsigned char *) malloc(*packet_size);
    d_packet[0] = 0x02; 
    d_packet[1] = sequence_num; 
    d_packet[2] = (data_field_size & 0xff00) >> 8; 
    d_packet[3] = data_field_size & 0x00ff;
    memcpy(d_packet+4, data_field, data_field_size);
    return d_packet;
}
int parseControlPacket(const unsigned char control, unsigned char* packet){
    if (packet[0] != control){
        return -1;
    }
    
    if(packet[1] == 0){ 
        int size_length = packet[2]; 
        
        if(packet[3+size_length] == 1){ 
            int name_length = packet[3+size_length+1]; 
            if (name_length != TX_FILENAME_SIZE){return -1;}
        }
        else {return -1;}
    }
    else return -1;
    return 0;

}

void applicationLayer(const char *serialPort, const char *role, int baudRate,
                      int nTries, int timeout, const char *filename){
    // CONNECTION
   
    LinkLayer link_layer;
    strcpy(link_layer.serialPort,serialPort); 
    link_layer.baudRate = baudRate;
    link_layer.nRetransmissions = nTries;
    link_layer.timeout = timeout;
    if (!strcmp(role, "tx")) { link_layer.role = LlTx;} 
    else if (!strcmp(role, "rx")) { link_layer.role = LlRx;}  
    else {perror("Error role not valid"); exit(-1);}
    if(llopen(link_layer) < 0) {perror("Unnable to connect to serial port"); exit(-1);}

    // CHOOSE ACTION BASED ON ROLE
    if (!strcmp(role, "tx")) {
         int sequence_num = 0;
        FILE *file = fopen(filename, "rb"); 
        if (file == NULL) {
            perror("Error opening file");
            exit(-1);
        }
        fseek(file, 0, SEEK_END); 
        long size_of_file = ftell(file);
        unsigned int control_packet_size;
        unsigned char * start_packet = makeControlPacket(1, &control_packet_size, size_of_file, filename);
        if (llwrite(start_packet, control_packet_size ) < 0){perror("Error writting start packet!"); exit(1);}
        free(start_packet);
        unsigned int data_packet_size;
        unsigned char file_section[MAX_PAYLOAD_SIZE];
        fseek(file, 0, SEEK_SET);
        size_t bytesRead =  fread(file_section, sizeof(unsigned char), MAX_PAYLOAD_SIZE, file);
        while (bytesRead > 0){
            unsigned char * d_packet = makeDataPacket(sequence_num, bytesRead, file_section, &data_packet_size);
            if(llwrite(d_packet, data_packet_size) < 0){perror("Error writting data packet!"); exit(1);}
            sequence_num = (sequence_num + 1) % 100;
            bytesRead =  fread(file_section, sizeof(unsigned char), MAX_PAYLOAD_SIZE, file);
            free(d_packet);
        }
        unsigned char * end_packet = makeControlPacket(3, &control_packet_size, size_of_file, filename);
        if(llwrite(end_packet, control_packet_size) < 0){perror("Error writting end packet!"); exit(1);}
        free(end_packet);
        if(llclose(TRUE) < 0){perror("Error llclose tx!"); exit(1);}

    }
    else { //role is rx
        unsigned char packet[MAX_PAYLOAD_SIZE+4+1]; 
        int I_packet_size = 0;
        while (!I_packet_size){
            I_packet_size = llread(packet);
        }
         int sequence_num = 0;
        if (parseControlPacket(1, packet) < 0) { perror("Errors in start packet!\n"); exit(1);}
        
        FILE *file_copy = fopen(filename, "wb");
        do{
            memset(packet, 0, MAX_PAYLOAD_SIZE+4+1);
            I_packet_size = llread(packet); 
            if (I_packet_size > 0 && packet[0] == 2){
                if (packet[1] != sequence_num){
                    perror("Error reading data packet - sequence number not correct!");
                    exit(1);
                }
                sequence_num = (sequence_num + 1) % 100;
                fwrite(packet+4, sizeof(unsigned char), I_packet_size-4, file_copy);
                
            }
            if(packet[0] == 3){break;} 
        }
        while (packet[0] != 3);
        if (parseControlPacket(3, packet) < 0) { perror("Errors in end packet!\n"); exit(1);}
        if(llclose(FALSE) < 0){perror("Error llclose rx!"); exit(1);}
        fclose(file_copy);
    }
    

}
