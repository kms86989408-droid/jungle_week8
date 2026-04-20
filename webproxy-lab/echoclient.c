// 이 파일에서 쓸 함수들을 가져온다.
#include "csapp.h"

// 프로그램이 여기서부터 시작된다.
int main(int argc, char **argv)
{
    // 서버와 연결되면 그 연결을 가리키는 번호가 생긴다.
    int clientfd;
    // host는 서버 주소를 담는다.
    // port는 서버 포트 번호를 담는다.
    // buf는 내가 입력한 글과 서버가 돌려준 글을 잠시 담아두는 공간이다.
    char *host, *port, buf[MAXLINE];
    // rio는 서버에서 오는 데이터를 한 줄씩 읽기 쉽게 도와준다.
    rio_t rio;

    // 이 프로그램은 실행할 때 값 3개가 필요하다.
    // argv[0]은 프로그램 이름이고,
    // argv[1]은 서버 주소,
    // argv[2]는 포트 번호다.
    if (argc != 3){
        // 실행 방법이 잘못되었으면 사용법을 보여준다.
        fprintf(stderr, "usage : %s <host> <port>\n", argv[0]);
        // 필요한 값이 없으니 여기서 끝낸다.
        exit(0);
    }
    // 첫 번째 입력값을 서버 주소로 저장한다.
    host = argv[1];
    // 두 번째 입력값을 서버 포트 번호로 저장한다.
    port = argv[2];

    // host와 port를 이용해서 서버에 접속한다.
    // 접속이 성공하면 clientfd에 연결 번호가 들어간다.
    clientfd = Open_clientfd(host, port);
    // 이제부터 clientfd를 통해 들어오는 데이터를
    // rio를 써서 한 줄씩 읽을 수 있게 준비한다.
    Rio_readinitb(&rio, clientfd);

    // 표준 입력(stdin), 즉 키보드에서 한 줄을 읽는다.
    // 한 줄을 읽을 때마다 아래 작업을 반복한다.
    // Ctrl+D 등을 눌러 입력이 끝나면 반복이 끝난다.
    while(Fgets(buf, MAXLINE, stdin) != NULL){
        // 방금 buf에 들어온 문장을 서버로 그대로 보낸다.
        // strlen(buf)는 지금 입력한 문자열 길이만큼만 보내겠다는 뜻이다.
        Rio_writen(clientfd, buf, strlen(buf));
        // 서버는 받은 내용을 다시 보내준다.
        // 그 한 줄을 다시 buf에 읽어온다.
        Rio_readlineb(&rio, buf, MAXLINE);
        // 서버가 돌려준 내용을 화면에 그대로 출력한다.
        Fputs(buf, stdout);
    }
    // 반복문이 끝났다는 것은 더 이상 보낼 입력이 없다는 뜻이다.
    // 서버와의 연결을 닫는다.
    Close(clientfd);
    // 프로그램을 끝낸다.
    exit(0);
}
