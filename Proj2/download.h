#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <netdb.h>
#include <stdbool.h>

#define MAX_LENGTH 100

#define SERVER_PORT 21

/*
response codes
*/
#define RESP_READY_AUTH 220 // 
#define RESP_USER_OK_PASS 331   //User name okay, need password.
#define RESP_LOGIN_SUCC 230   //User logged in, proceed.
#define PASV_SUCC 227   //Entering Passive Mode (h1,h2,h3,h4,p1,p2).
// #define RETR_SUCC 250    //Requested file action okay, completed. - not for RETR IDK WHAT THIS IS FOR
#define DATA_CONNECT_OPEN 150     //File status okay; about to open data connection.
#define DATA_CONNECTION_OPEN 125     //File status okay; about to open data connection.
#define FILE_TRANSFER_SUCC 226  //Closing data connection.
#define FILE_TRANSFER_ABNORMAL 426

int getIp(char* host);

int clientTCP(char* ip, int port);

int user_auth(const int socketfd, const char * username_);

int pass_auth(const int socketfd, const char * password);

int get_server_response(const int socketfd);

int get_pasv_response(const int socketfd, char *ip, int *port);

int pasv(const int socketfd, char *ip, int *port);

int request_file_transfer(const int socketfd, char *filename );

int transfer_file(const int socketfdA, const int socketfdB, char *filename);

int closeSocket(int sockfd);
