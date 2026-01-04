#include "download.h"

char username[MAX_LENGTH];
char password[MAX_LENGTH];
char host[MAX_LENGTH];
char url_path[MAX_LENGTH];
char file_name[MAX_LENGTH];

char * global_ip;

int parseUrl(char* url){
    char * it;
    it = strstr(url, "ftp://"); // check if the substring 'ftp://' exists in the string
    if(it == NULL){
        printf("URL provided is not correct.\n");
        return 1;
    }
    else{
        char* host_start;
        it += 6; // i goes to the position after 'ftp://'
        char * at = strstr(it, "@"); // check if there is a @ in the url string
        if (at != NULL) // url has the format : ftp://username:password@host/url_path
        {
            char *colon = strchr(it, ':'); // find index of ':'
            if (colon != NULL && colon < at)
            {
                strncpy(username, it, colon - it); // copy from start to the ':' to 
                strncpy(password, colon + 1, at - colon - 1); // copy from ':' to '@' to password
                password[at - colon -1] = '\0';
            }
            host_start = at + 1; // host is after '@'
        }
        else{ // url has the format : ftp://host/url_path
            host_start = it;
            strcpy(username, "anonymous");
            strcpy(password, "password");
        }
        char * url_path_start;

        url_path_start = strchr(host_start, '/'); // after host, '/' marks the beggining of the url_path
        if(url_path_start != NULL){

            strncpy(host, host_start, url_path_start - host_start); // copies the host to host
            char *last_slash = strrchr(url_path_start + 1, '/'); // find the last '/'

            if (last_slash != NULL) {
                strcpy(url_path, url_path_start + 1); // copy the url_path and the file to respective buffers
                strcpy(file_name, last_slash + 1);
            } else {
                strcpy(url_path, url_path_start + 1); // copy the url_path and the file to respective buffers
                strcpy(file_name, url_path_start + 1);
            }
        }
        else{
            return 1;
        }
    }
    if (username[0] == '\0'){
        printf("error incorrect username\n");
        printf("./download ftp://[<user>:<password>@]<host>/<url-path>\n");
        exit(-1);
    }
    if (password[0] == '\0'){
        printf("error incorrect password\n");
        printf("./download ftp://[<user>:<password>@]<host>/<url-path>\n");
        exit(-1);
    }
    if (host[0] == '\0' || file_name[0] == '\0'){
        printf("incorrect url\n");
        printf("./download ftp://[<user>:<password>@]<host>/<url-path>\n");
        exit(-1);
    }
    return 0;
}

// get ip from the host
int getIp(char* host_){//host){
    struct hostent *h;

    if ((h = gethostbyname(host_)) == NULL) {
        herror("Error in gethostbyname()");
        exit(-1);
    }

    global_ip = inet_ntoa(*((struct in_addr *) h->h_addr));
    printf("Host name  : %s\n", h->h_name);
    printf("IP Address : %s\n",  global_ip); // printf("IP Address : %s\n", inet_ntoa(*((struct in_addr *) h->h_addr)));
    
    return 0;
}

// Create socket
int clientTCP(char* ip, int port){

    int sockfd;
    struct sockaddr_in server_addr;
    /*server address handling*/
    bzero((char *) &server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);    /*32 bit Internet address network byte ordered*/
    server_addr.sin_port = htons(port);        /*server TCP port must be network byte ordered */
    /*open a TCP socket*/
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket()");
        exit(-1);
    }
    /*connect to the server*/
    if (connect(sockfd,
                (struct sockaddr *) &server_addr,
                sizeof(server_addr)) < 0) {
        perror("connect()");
        exit(-1);
    }
    return sockfd;
}


int user_auth(const int socketfd, const char * username_){
    printf("\nAuthentication:\n");
    char USER_cmd[4 + 1 + strlen(username_) + 2];
    sprintf(USER_cmd, "USER %s\r\n", username_);
    printf("User: %s\n", USER_cmd);
    if (write( socketfd, USER_cmd, strlen(USER_cmd)) == -1){printf("Error: writing Username\n"); return 1;}
    if (get_server_response(socketfd) !=  RESP_USER_OK_PASS){ printf("Error: Authentication refused\n"); return 1;}
    return 0;

}

int pass_auth(const int socketfd, const char * password_){
    char PASS_cmd[4 + 1 + strlen(password_) + 2];
    sprintf(PASS_cmd, "PASS %s\r\n", password_);
    printf("Password: %s\n", PASS_cmd);
    if (write( socketfd, PASS_cmd, strlen(PASS_cmd)) == -1){printf("Error: writing Password\n"); return 1;}
    sleep(5);
    if (get_server_response(socketfd) !=  RESP_LOGIN_SUCC){ printf("Error: Authentication refused"); return 1;}
    return 0;
}

int get_server_response(const int socketfd){

    char byte;
    char buf[MAX_LENGTH];
    char code[3];
    int bytes;
    bytes = read(socketfd, &buf, MAX_LENGTH);
    buf[3] = '\0';
    int resp = atoi(buf);
    bool crlf = false;
    while(bytes == MAX_LENGTH){
        crlf = false;
        bytes = read(socketfd, &buf, MAX_LENGTH);
        if (strstr(buf, "\r\n") != NULL) {
            crlf = true;
        } 
    }
    if (crlf){
        printf("/r/n found\n");
    }
    printf("Response from server: %d\n", resp);
    return resp;
}

int pasv(const int socketfd, char *ip, int *port){
    printf("\nEntering Passive mode\n");
    printf("PASV\n");
    char PASV_cmd[4 + 1 + 2];
    sprintf(PASV_cmd, "pasv\r\n");
    if (write( socketfd, PASV_cmd, strlen(PASV_cmd)) == -1){printf("Error: writing to enter passive mode"); return 1;}
    if (get_pasv_response(socketfd, ip, port) !=  PASV_SUCC){ printf("Error: passive mode refused"); return 1;}
    return 0;

}

int get_pasv_response(const int socketfd, char *ip, int *port){
    int bytes;
    char buf[MAX_LENGTH];
    bytes = read(socketfd, &buf, MAX_LENGTH);
    buf[3] = '\0';
    int resp = atoi(buf);
    buf[0] = ' ';
    buf[1] = ' ';
    buf[2] = ' ';
    buf[3] = ' ';
    int h1 = 2;
    int h2, h3, h4;
    int port1, port2;
    printf("Response from server: %d\n", resp);
    if(resp != PASV_SUCC){printf("Error entering Passive mode\n"); return 1;}
    
    if (sscanf(buf, "%*[^()](%d,%d,%d,%d,%d,%d)", &h1, &h2, &h3, &h4, &port1, &port2) != 6) {
        printf("Failed to parse IP and port in PASV RESPONSE.\n");
        exit(-1);  // Return error if parsing failed
    }
    *port = port1 * 256 + port2;
    sprintf(ip, "%d.%d.%d.%d", h1, h2, h3, h4);
    bool crlf = false;
    if (bytes < MAX_LENGTH){
        if (strstr(buf, "\r\n") != NULL) {
            crlf = true;
        } 
    }
    else{
        while(bytes == MAX_LENGTH){
            crlf = false;
            bytes = read(socketfd, &buf, MAX_LENGTH);
            if (strstr(buf, "\r\n") != NULL) {
                crlf = true;
            } 
        }
    }
    
    if (!crlf){
        return 1;
    }
    printf("/r/n found\n");
    printf("ip: %s, port: %d\n", ip, *port);
    return resp;
    
}


int request_file_transfer(const int socketfd, char *filename ){
    printf("\nRequesting file: %s\n", url_path);
    char RETR_cmd[4 + 1 + strlen(filename) + 2];
    sprintf(RETR_cmd, "RETR %s\r\n", filename);
    if (write(socketfd, RETR_cmd, strlen(RETR_cmd)) == -1){ printf("Error: writing request\n");return 1;}
    int response = get_server_response(socketfd);
    if ((response != DATA_CONNECT_OPEN) && (response != DATA_CONNECTION_OPEN)){ printf("Error: Data connection couldn't open\n"); return 1;}
    return 0;
}


int transfer_file(const int socketfdA, const int socketfdB, char *filename){
    printf("\nTransfering file: %s\n", file_name);
    FILE *file = fopen(filename, "wb");
    if (file == NULL) {
        printf("Failed to open/create file for writing");
        return 1;
    }

    int bytesRead, bytesWritten;
    char buffer[MAX_LENGTH];
    do{
        bytesRead = read(socketfdB, buffer, MAX_LENGTH);
        bytesWritten = fwrite(buffer, 1, bytesRead, file); // write from buffer to file elements each with size = 1 byte, there are bytesRead elements
        if (bytesRead < 0){
            printf("Error reading from data socket");
            fclose(file);
            return 1;
        }
        if (bytesWritten < bytesRead) {
            printf("Failed to write to file");
            fclose(file);
            return 1;
        }
    }
    while(bytesRead > 0);
    fclose(file);
    int response = get_server_response(socketfdA);
    if (response == FILE_TRANSFER_ABNORMAL)
    {
        printf("File transfer had abnormal behavior\n");
        return 1;
    }
    
    if (response != FILE_TRANSFER_SUCC){ printf("Error in Transfer\n"); return 1;}
    return 0;
}

int closeSocket(int sockfd){
    if (close(sockfd)<0) {
        perror("error while closing socket");
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("./download ftp://[<user>:<password>@]<host>/<url-path>\n");
        exit(-1);
    }
    if(parseUrl(argv[1])){
        printf("Error parsing url\n");
        printf("./download ftp://[<user>:<password>@]<host>/<url-path>\n");
        exit(-1);
    }

    printf("Username : %s\n", username);
    printf("Password : %s\n", password);
    printf("Host : %s\n", host);
    printf("Path : %s\n", url_path);
    printf("File : %s\n", file_name);
    
    if (getIp(host) != 0){ exit(-1);}
    
    int socketAfd = clientTCP(global_ip, SERVER_PORT);
    if (get_server_response(socketAfd) != RESP_READY_AUTH){ printf("Error connecting to server\n"); closeSocket(socketAfd); exit(-1);}

    if (user_auth(socketAfd, username) != 0){closeSocket(socketAfd); exit(-1);}
    if (pass_auth(socketAfd, password) != 0){closeSocket(socketAfd); exit(-1);}

    printf("Authentication successfull!\n");

    char ipB[16];
    int portB;
    if (pasv(socketAfd, ipB, &portB) != 0){printf("Error entering passive mode\n"); closeSocket(socketAfd); exit(-1);}
    int socketBfd = clientTCP(ipB, portB);
    printf("In passive mode\n");
    if (request_file_transfer(socketAfd, url_path) != 0){ closeSocket(socketAfd); closeSocket(socketBfd); exit(-1);}
    if (transfer_file(socketAfd, socketBfd, file_name) != 0){ closeSocket(socketAfd); closeSocket(socketBfd); exit(-1);}
    printf("Transfer successful\n");
    if (closeSocket(socketAfd)){exit(-1);}
    if (closeSocket(socketBfd)){exit(-1);}
    printf("Connection closed\n");
    return 0;
}
