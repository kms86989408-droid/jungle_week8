/* $begin tinymain */
/*
 * tiny.c - A simple, iterative HTTP/1.0 Web server that uses the
 *     GET method to serve static and dynamic content.
 *
 * Updated 11/2019 droh
 *   - Fixed sprintf() aliasing issue in serve_static(), and clienterror().
 */
#include "csapp.h"

/* 함수 선언 (프로토타입) - 아래에서 구현됨 */
void doit(int fd);
void read_requesthdrs(rio_t *rp);
int parse_uri(char *uri, char *filename, char *cgiargs);
void serve_static(int fd, char *filename, int filesize, int is_static);
void get_filetype(char *filename, char *filetype);
void serve_dynamic(int fd, char *filename, char *cgiargs, char *method);
void clienterror(int fd, char *cause, char *errnum, char *shortmsg,
                 char *longmsg);

/*
 * main - 서버 진입점
 *   1) 포트를 열어 클라이언트 연결을 기다림 (listen)
 *   2) 연결이 오면 accept → doit → close 반복
 *   단순 반복(iterative) 서버: 한 번에 요청 하나씩 처리
 */
int main(int argc, char **argv)
{
  int listenfd, connfd;
  char hostname[MAXLINE], port[MAXLINE];
  socklen_t clientlen;
  struct sockaddr_storage clientaddr; /* 클라이언트 주소 저장 (IPv4/IPv6 모두 수용) */

  /* 인자 확인: ./tiny <port> 형태로만 실행 가능 */
  if (argc != 2)
  {
    fprintf(stderr, "usage: %s <port>\n", argv[0]);
    exit(1);
  }

  /* 지정한 포트로 listen 소켓 열기 */
  listenfd = Open_listenfd(argv[1]);
  while (1)
  {
    clientlen = sizeof(clientaddr);

    /* 클라이언트 연결 수락 → connfd: 클라이언트와 통신할 소켓 fd */
    connfd = Accept(listenfd, (SA *)&clientaddr,
                    &clientlen); // line:netp:tiny:accept

    /* 클라이언트 IP/포트 이름 얻기 (로그 출력용) */
    Getnameinfo((SA *)&clientaddr, clientlen, hostname, MAXLINE, port, MAXLINE,
                0);
    printf("Accepted connection from (%s, %s)\n", hostname, port);

    doit(connfd);  /* 요청 처리 */  // line:netp:tiny:doit
    Close(connfd); /* 처리 완료 후 연결 닫기 */ // line:netp:tiny:close
  }
}

/*
 * doit - HTTP 요청 한 건을 처리하는 핵심 함수
 *   요청 라인 파싱 → URI 분석 → 정적/동적 콘텐츠 분기
 */
void doit(int fd)
{
  int is_static;           /* 1: 정적 파일, 0: 동적(CGI) */
  struct stat sbuf;        /* 파일 메타데이터 (크기, 권한 등) */
  char buf[MAXLINE], method[MAXLINE], uri[MAXLINE], version[MAXLINE];
  char filename[MAXLINE], cgiargs[MAXLINE]; /* 파일 경로, CGI 쿼리 인자 */
  rio_t rio;               /* Robust I/O 버퍼 (내부적으로 read 래핑) */

  /* ── 요청 라인 읽기 ──────────────────────────────────────
   * 예: "GET /home.html HTTP/1.1\r\n"
   * Rio_readinitb: rio 버퍼를 fd에 연결
   * Rio_readlineb: 한 줄(\n까지) 읽기
   */
  Rio_readinitb(&rio, fd);
  Rio_readlineb(&rio, buf, MAXLINE);
  printf("Request headers: \n");
  printf("%s", buf);

  /* 요청 라인을 공백 기준으로 분리: method, uri, version */
  sscanf(buf, "%s %s %s", method, uri, version);

  int is_head = !strcasecmp(method, "HEAD");
  /* GET 이외의 메서드(POST, PUT 등)는 미구현 → 501 반환 */
  if(strcasecmp(method, "GET") && !is_head){
    clienterror(fd, method, "501", "Not implemented", "Tiny does not implement this method");
    return;
  }

  /* 나머지 요청 헤더들 읽어서 버리기 (빈 줄 \r\n 이 나올 때까지) */
  read_requesthdrs(&rio);

  /* ── URI 파싱 ────────────────────────────────────────────
   * URI → 실제 파일 경로(filename) + CGI 인자(cgiargs)
   * 반환값: 1(정적), 0(동적)
   */
  is_static = parse_uri(uri, filename, cgiargs);

  /* 파일이 존재하지 않으면 404 */
  if(stat(filename, &sbuf) < 0){
    clienterror(fd, filename, "404", "Not found", "Tiny couldn't find this file");
    return;
  }

  if(is_static){ /* ── 정적 콘텐츠 서빙 ── */
    /* 일반 파일(S_ISREG)이고 읽기 권한(S_IRUSR)이 있어야 함 */
    if(!(S_ISREG(sbuf.st_mode)) || !(S_IRUSR & sbuf.st_mode)){
      clienterror(fd, filename, "403", "Forbiden", "Tiny couldn't read the file");
      return;
    }
    serve_static(fd, filename, sbuf.st_size,is_head);
  }
  else{ /* ── 동적 콘텐츠 서빙 (CGI) ── */
    /* 일반 파일이고 실행 권한(S_IXUSR)이 있어야 함 */
    if(!(S_ISREG(sbuf.st_mode)) || !(S_IXUSR & sbuf.st_mode)){
      clienterror(fd, filename, "403", "Forbidden", "Tiny couldn't run the CGI program");
      return;
    }
    serve_dynamic(fd, filename, cgiargs, method);
  }
}

/*
 * clienterror - 클라이언트에게 HTTP 에러 응답 전송
 *   HTML body를 직접 만들어서 상태 코드와 함께 전송
 *   예: 404 Not Found, 403 Forbidden, 501 Not Implemented
 */
void clienterror(int fd, char *cause, char *errnum, char *shortmsg, char *longmsg)
{
  char buf[MAXLINE], body[MAXBUF];

  /* HTML 응답 body 조립 */
  sprintf(body, "<html><title>Tiny Error</title>");
  sprintf(body, "%s<body bgcolor=""ffffff"">\r\n", body);
  sprintf(body, "%s%s: %s\r\n", body, errnum, shortmsg);
  sprintf(body, "%s<p>%s: %s\r\n", body, longmsg, cause);
  sprintf(body, "%s<hr><em>The Tiny Web server</em>\r\n", body);

  /* HTTP 응답 헤더 전송 후 body 전송 */
  sprintf(buf, "HTTP/1.0 %s %s\r\n", errnum, shortmsg);
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Content-type: text/html\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Content-length: %d\r\n\r\n", (int)strlen(body));
  Rio_writen(fd, buf, strlen(buf));
  Rio_writen(fd, body, strlen(body));
}

/*
 * read_requesthdrs - 요청 헤더를 모두 읽어서 버림
 *   HTTP 헤더의 끝은 빈 줄("\r\n") 이므로 그때까지 반복
 *   (Tiny는 헤더 내용을 실제로 활용하지 않음)
 */
void read_requesthdrs(rio_t *rp)
{
  char buf[MAXLINE];

  Rio_readlineb(rp, buf, MAXLINE);
  while(strcmp(buf, "\r\n")){   /* "\r\n"(빈 줄)이 나오면 헤더 끝 */
    Rio_readlineb(rp, buf, MAXLINE);
    printf("%s", buf);
  }
  return;
}

/*
 * parse_uri - URI를 파일 경로와 CGI 인자로 분리
 *   - URI에 "cgi-bin"이 없으면 → 정적 파일, return 1
 *   - URI에 "cgi-bin"이 있으면  → 동적(CGI), return 0
 *
 *   정적 예시: /home.html         → filename="./home.html", cgiargs=""
 *   동적 예시: /cgi-bin/adder?x=1 → filename="./cgi-bin/adder", cgiargs="x=1"
 */
int parse_uri(char *uri, char *filename, char *cgiargs)
{
  char *ptr;

  if(!strstr(uri, "cgi-bin")){ /* 정적 콘텐츠 */
    strcpy(cgiargs, "");       /* CGI 인자 없음 */
    strcpy(filename, ".");
    strcat(filename, uri);     /* "./URI" 형태로 경로 조립 */
    /* URI가 "/"로 끝나면 기본 파일 home.html을 붙임 */
    if(uri[strlen(uri)-1] == '/')
      strcat(filename, "home.html");
    return 1;
  }
  else{ /* 동적 콘텐츠 */
    /* '?' 뒤가 쿼리 스트링(CGI 인자): /cgi-bin/adder?x=1&y=2 */
    ptr = index(uri, '?');
    if(ptr){
      strcpy(cgiargs, ptr+1); /* '?' 이후를 cgiargs로 복사 */
      *ptr = '\0';            /* URI에서 '?' 이후 잘라내기 */
    }
    else
      strcpy(cgiargs, "");
    strcpy(filename, ".");
    strcat(filename, uri);    /* "./cgi-bin/adder" 형태로 경로 조립 */
    return 0;
  }
}

/*
 * serve_static - 정적 파일을 읽어 클라이언트에 전송
 *   mmap으로 파일을 메모리에 매핑한 뒤 Rio_writen으로 소켓에 씀
 *   (커널 버퍼를 직접 참조하므로 read보다 효율적)
 */
void serve_static(int fd, char *filename, int filesize, int is_head)
{
  int srcfd;
  char *srcp, filetype[MAXLINE], buf[MAXBUF];

  /* 파일 확장자로 Content-type 결정 */
  get_filetype(filename, filetype);

  /* HTTP 응답 헤더 조립 후 전송 */
  sprintf(buf, "HTTP/1.0 200 OK\r\n");
  sprintf(buf, "%sServer: Tiny Web Server\r\n", buf);
  sprintf(buf, "%sConnection: close\r\n", buf);
  sprintf(buf, "%sContent-length: %d\r\n", buf, filesize);
  sprintf(buf, "%sContent-type: %s\r\n\r\n", buf, filetype); /* 빈 줄로 헤더 끝 표시 */
  Rio_writen(fd, buf, strlen(buf));
  
  if(is_head)
    return;
  printf("Response headers:\n");
  printf("%s", buf);

  /* 파일을 메모리에 매핑 (읽기 전용, 프라이빗 복사) */
  srcfd = Open(filename, O_RDONLY, 0);
  // srcp = Mmap(0, filesize, PROT_READ, MAP_PRIVATE, srcfd, 0);
  srcp = malloc(filesize);  // malloc으로 버퍼 확보
  rio_readn(srcfd, srcp, filesize);
  Close(srcfd);           /* mmap 후에는 fd 닫아도 됨 */
  Rio_writen(fd, srcp, filesize); /* 매핑된 메모리를 소켓으로 전송 */
  // Munmap(srcp, filesize); /* 메모리 매핑 해제 */
  free(srcp);
}

/*
 * get_filetype - 파일 확장자로 MIME 타입 결정
 *   브라우저가 파일을 올바르게 렌더링하려면 Content-type이 필요
 */
void get_filetype(char *filename, char *filetype)
{
  if(strstr(filename, ".html"))
    strcpy(filetype, "text/html");
  else if(strstr(filename, ".gif"))
    strcpy(filetype, "image/gif");
  else if(strstr(filename, ".png"))
    strcpy(filetype, "image/png");
  else if(strstr(filename, ".jpg"))
    strcpy(filetype, "image/jpeg");
  else if(strstr(filename, ".mpg"))
    strcpy(filetype, "video/mpeg");
  else
    strcpy(filetype, "text/plain"); /* 알 수 없는 타입은 plain text */
}

/*
 * serve_dynamic - CGI 프로그램을 fork+exec로 실행하여 동적 콘텐츠 생성
 *
 *   흐름:
 *     1) 부모: HTTP 응답 첫 줄(200 OK) 전송
 *     2) fork() → 자식 프로세스 생성
 *     3) 자식: QUERY_STRING 환경변수 설정 → stdout을 소켓으로 리다이렉트
 *              → CGI 프로그램 실행 (execve)
 *     4) 부모: 자식 종료 대기 (Wait)
 *
 *   자식이 CGI 프로그램의 출력을 직접 소켓에 씀
 */
void serve_dynamic(int fd, char *filename, char *cgiargs, char *method)
{
  char buf[MAXLINE], *emptylist[] = {NULL};

  /* HTTP 응답 첫 부분은 부모가 미리 전송 */
  sprintf(buf, "HTTP/1.0 200 OK\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Server: Tiny Web Server\r\n");
  Rio_writen(fd, buf ,strlen(buf));

  if(Fork() == 0){ /* 자식 프로세스 */
    /* CGI 표준: 쿼리 인자를 QUERY_STRING 환경변수로 전달 */
    setenv("QUERY_STRING", cgiargs, 1);
    setenv("REQUEST_METHOD", method, 1);

    /* 자식의 stdout(fd=1)을 클라이언트 소켓으로 교체
     * → CGI 프로그램이 printf하면 클라이언트로 바로 전달됨 */
    Dup2(fd, STDOUT_FILENO);

    /* CGI 프로그램 실행 (현재 프로세스 이미지를 교체) */
    Execve(filename, emptylist, environ);
  }
  Wait(NULL); /* 부모: 자식이 끝날 때까지 대기 (좀비 프로세스 방지) */
}
