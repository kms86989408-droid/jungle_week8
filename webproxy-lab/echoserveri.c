// 이 파일에서 쓸 함수들을 가져온다.
#include "csapp.h"

// 한 클라이언트에게서 받은 내용을 그대로 다시 보내는 함수다.
void echo(int connfd);

// 서버 프로그램은 여기서부터 시작된다.
int main(int argc, char **argv)
{
    // listenfd는 서버가 손님을 기다릴 때 쓰는 소켓이다.
    // connfd는 실제로 손님 한 명과 연결되었을 때 쓰는 소켓이다.
    int listenfd, connfd;
    // 클라이언트 주소 정보의 크기를 저장한다.
    socklen_t clientlen;
    // 접속한 클라이언트의 주소 정보를 담아두는 공간이다.
    struct sockaddr_storage clientaddr;
    // 클라이언트 주소와 포트를 사람이 읽을 수 있는 글자로 담는다.
    char client_hostname[MAXLINE], client_port[MAXLINE];

    // 서버는 실행할 때 포트 번호 하나를 받아야 한다.
    // argv[0]은 프로그램 이름이고,
    // argv[1]은 서버가 기다릴 포트 번호다.
    if(argc != 2){
        // 실행 방법이 잘못되었으면 사용법을 보여준다.
        fprintf(stderr, "usage : %s <port> \n", argv[0]);
        // 포트 번호가 없으니 서버를 열 수 없어서 끝낸다.
        exit(0);
    }

    // argv[1]에 들어 있는 포트 번호로 서버를 연다.
    // 이제 이 서버는 해당 포트에서 접속을 기다리게 된다.
    listenfd = Open_listenfd(argv[1]);
    // 서버는 보통 한 번 켜지면 계속 돌아가야 하므로 무한 반복한다.
    while(1){
        // 새 클라이언트를 받을 때마다 주소 구조체 크기를 다시 넣어준다.
        clientlen = sizeof(struct sockaddr_storage);
        // 누가 접속할 때까지 여기서 기다린다.
        // 접속이 오면 connfd에 그 클라이언트와 연결된 소켓 번호가 들어간다.
        connfd = Accept(listenfd, (SA *)&clientaddr, &clientlen);
        // clientaddr 안에 들어 있는 주소 정보를
        // 사람이 읽기 쉬운 문자열 형태로 바꾼다.
        Getnameinfo((SA *) &clientaddr, clientlen, client_hostname, MAXLINE, client_port, MAXLINE, 0);
        // 어떤 클라이언트가 접속했는지 서버 화면에 보여준다.
        printf("Connected to (%s, %s)\n", client_hostname, client_port);
        // 이 클라이언트가 보내는 내용을 받아서
        // 그대로 다시 돌려주는 일을 한다.
        echo(connfd);
        // 이 클라이언트와의 일이 끝났으니 연결을 닫는다.
        Close(connfd);
    }
    // 위에서 무한 반복하므로 여기까지는 오지 않는다.
    exit(0);
}

// 클라이언트가 보낸 내용을 그대로 돌려주는 함수다.
void echo(int connfd)
{
    // n에는 한 번 읽을 때마다 몇 바이트를 읽었는지가 들어간다.
    size_t n;
    // buf는 클라이언트가 보낸 한 줄을 담아두는 공간이다.
    char buf[MAXLINE];
    // rio는 connfd에서 들어오는 데이터를 읽기 쉽게 도와준다.
    rio_t rio;

    // connfd를 통해 들어오는 데이터를 읽을 준비를 한다.
    Rio_readinitb(&rio, connfd);
    // 클라이언트가 연결을 끊을 때까지 계속 반복한다.
    // 한 번 반복할 때마다 한 줄을 읽는다.
    while ((n = Rio_readlineb(&rio, buf, MAXLINE)) != 0) {
        // 이번에 몇 바이트를 받았는지 서버 화면에 출력한다.
        // 보통 엔터를 누르면 개행 문자도 함께 포함된다.
        printf("server received %d bytes\n", (int)n);
        // buf에 들어 있는 내용을 그대로 다시 클라이언트에게 보낸다.
        // 그래서 이 서버를 echo 서버라고 부른다.
        Rio_writen(connfd, buf, n);
    }
}
