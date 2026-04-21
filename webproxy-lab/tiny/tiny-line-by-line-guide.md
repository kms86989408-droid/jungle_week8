# Tiny (`tiny.c`) 줄단위 해설본

## 보는 방법

이 문서는 `tiny.c`를 위에서 아래로 읽을 때 헷갈리기 쉬운 부분을 라인 범위별로 설명한 해설본이다.  
원본 코드를 펼쳐놓고 이 문서를 같이 보는 식으로 공부하면 가장 효과적이다.

원본 파일:
[tiny.c](/Users/myeongseokko/work-space/jungle/week8/webproxy_lab_docker/webproxy-lab/tiny/tiny.c)

---

## 1. 파일 시작부: 프로그램 정체와 함수 선언

### `1-9`

- 파일 주석에서 Tiny가 어떤 서버인지 바로 설명한다.
- 핵심 문장은 "simple, iterative HTTP/1.0 Web server"다.
- 즉, 작고 단순하며, 한 번에 요청 하나씩 처리하는 서버라는 뜻이다.
- `#include "csapp.h"`는 소켓, RIO, 프로세스 관련 래퍼 함수를 쓰기 위해 필요하다.

### `11-19`

- 아래쪽에서 구현될 함수들의 프로토타입 선언이다.
- `main`에서 `doit`를 부르고, `doit` 안에서 다시 여러 함수를 부르기 때문에 미리 선언해둔다.

함수 목록을 보면 전체 구조가 미리 보인다.

- `doit`: 요청 1건 처리
- `read_requesthdrs`: 나머지 헤더 읽기
- `parse_uri`: URI 해석
- `serve_static`: 정적 파일 응답
- `get_filetype`: MIME 타입 판별
- `serve_dynamic`: CGI 실행
- `clienterror`: 에러 응답

---

## 2. `main`: 서버의 시작과 무한 반복

### `27-32`

```c
int listenfd, connfd;
char hostname[MAXLINE], port[MAXLINE];
socklen_t clientlen;
struct sockaddr_storage clientaddr;
```

여기서 중요한 변수는 둘이다.

- `listenfd`: 서버가 연결을 기다리는 소켓
- `connfd`: 특정 클라이언트와 통신하는 소켓

`sockaddr_storage`를 쓰는 이유:

- IPv4, IPv6를 모두 담을 수 있도록 충분히 큰 구조체이기 때문이다.

### `34-39`

- 프로그램 인자를 검사한다.
- Tiny는 `./tiny <port>` 형식으로만 실행한다.
- 포트 번호를 반드시 받아야 어느 포트에서 대기할지 알 수 있다.

### `42`

```c
listenfd = Open_listenfd(argv[1]);
```

이 한 줄이 아주 중요하다.

- 서버 소켓 생성
- `bind`
- `listen`

같은 작업이 래퍼 함수 안에서 처리된다.  
즉, 이 시점부터 Tiny는 "해당 포트에서 연결을 받을 준비"가 된 상태다.

### `43-58`

```c
while (1) {
    ...
    connfd = Accept(...);
    ...
    doit(connfd);
    Close(connfd);
}
```

이 부분이 서버의 반복 루프다.

동작 흐름:

1. 클라이언트 연결을 기다린다.
2. 연결이 오면 `connfd`를 얻는다.
3. `doit(connfd)`로 요청을 처리한다.
4. 끝나면 연결을 닫는다.
5. 다시 다음 연결을 기다린다.

공부 포인트:

- 이 구조 때문에 Tiny는 반복형(iterative) 서버다.
- 요청을 하나 처리하는 동안 다음 요청은 대기한다.

### `52-54`

- `Getnameinfo`는 클라이언트 주소를 사람이 읽을 수 있는 host/port 문자열로 바꿔준다.
- 디버깅할 때 어떤 클라이언트가 접속했는지 확인하기 좋다.

---

## 3. `doit`: 요청 처리의 중심

### `65-71`

```c
int is_static;
struct stat sbuf;
char buf[MAXLINE], method[MAXLINE], uri[MAXLINE], version[MAXLINE];
char filename[MAXLINE], cgiargs[MAXLINE];
rio_t rio;
```

이 변수들은 `doit`의 핵심 상태값들이다.

- `buf`: 요청 라인과 헤더를 읽는 버퍼
- `method`, `uri`, `version`: 요청 첫 줄을 분리한 결과
- `filename`: 실제 파일 경로
- `cgiargs`: CGI 쿼리 문자열
- `sbuf`: `stat` 결과
- `rio`: Robust I/O 버퍼 상태

### `78-81`

```c
Rio_readinitb(&rio, fd);
Rio_readlineb(&rio, buf, MAXLINE);
printf("Request headers: \n");
printf("%s", buf);
```

여기서 하는 일:

- `fd`에 대해 버퍼드 입력을 준비한다.
- HTTP 요청의 첫 줄을 읽는다.

예를 들어 브라우저는 이런 첫 줄을 보낸다.

```http
GET /home.html HTTP/1.1
```

이 첫 줄이 Tiny가 요청을 해석하는 출발점이다.

### `84`

```c
sscanf(buf, "%s %s %s", method, uri, version);
```

요청 첫 줄을 세 덩어리로 쪼갠다.

- `method` -> `GET`
- `uri` -> `/home.html`
- `version` -> `HTTP/1.1`

공부 포인트:

- HTTP 요청의 최소 핵심 정보가 이 한 줄에 다 들어 있다.

### `87-90`

```c
if (strcasecmp(method, "GET")) {
    clienterror(..., "501", "Not implemented", ...);
    return;
}
```

여기서는 `GET`만 허용한다.

- `strcasecmp`는 대소문자를 무시하고 비교한다.
- 결과가 0이면 같다는 뜻이다.
- 0이 아니면 `GET`이 아니므로 에러 응답을 보낸다.

즉:

- `GET` -> 계속 진행
- `POST`, `PUT`, `DELETE` -> 501 반환

### `93`

```c
read_requesthdrs(&rio);
```

요청 첫 줄 다음에 오는 헤더들을 읽는다.  
Tiny는 읽기만 하고 실질적으로 활용하지는 않는다.

### `99`

```c
is_static = parse_uri(uri, filename, cgiargs);
```

이 한 줄이 "정적 파일을 보낼지, CGI를 실행할지"를 결정하는 분기점이다.

결과:

- `1`이면 정적 콘텐츠
- `0`이면 동적 콘텐츠

동시에 부수 효과로:

- `filename`이 채워지고
- `cgiargs`가 채워진다

### `102-105`

```c
if (stat(filename, &sbuf) < 0) {
    clienterror(..., "404", "Not found", ...);
    return;
}
```

`stat`은 매우 중요하다.

이 시점에서 확인하는 것:

- 파일이 존재하는가
- 메타데이터를 읽을 수 있는가

실패하면:

- Tiny는 `404 Not Found`를 보낸다.

### `107-123`

이제 정적/동적으로 나눠서 처리한다.

정적 분기:

```c
if (!(S_ISREG(sbuf.st_mode)) || !(S_IRUSR & sbuf.st_mode))
```

의미:

- 일반 파일이어야 하고
- 읽기 권한이 있어야 한다

동적 분기:

```c
if (!(S_ISREG(sbuf.st_mode)) || !(S_IXUSR & sbuf.st_mode))
```

의미:

- 일반 파일이어야 하고
- 실행 권한이 있어야 한다

왜 다를까:

- 정적 파일은 읽어야 하므로 read 권한이 필요하다.
- CGI 프로그램은 실행해야 하므로 execute 권한이 필요하다.

---

## 4. `clienterror`: 에러 응답 만들기

### `130-149`

이 함수는 HTTP 에러 메시지를 직접 만들어서 보낸다.

동작 흐름:

1. HTML body를 문자열로 조립한다.
2. 상태 줄을 만든다.
3. `Content-type`, `Content-length`를 만든다.
4. body를 전송한다.

핵심 이해:

- 에러 응답도 결국은 HTTP 형식의 텍스트다.
- 브라우저가 에러 페이지를 보여주는 것도 서버가 보낸 HTML 덕분이다.

특히 볼 부분:

```c
sprintf(buf, "HTTP/1.0 %s %s\r\n", errnum, shortmsg);
```

이 줄은 상태 줄(status line)을 만든다.  
예를 들어:

```http
HTTP/1.0 404 Not Found
```

---

## 5. `read_requesthdrs`: 빈 줄이 나올 때까지 읽기

### `156-166`

```c
Rio_readlineb(rp, buf, MAXLINE);
while (strcmp(buf, "\r\n")) {
    Rio_readlineb(rp, buf, MAXLINE);
    printf("%s", buf);
}
```

핵심 개념:

- HTTP 요청 헤더는 빈 줄 하나로 끝난다.
- 그래서 `"\r\n"`이 나올 때까지 반복해서 읽는다.

이 함수가 필요한 이유:

- 요청 첫 줄만 읽고 끝내면 소켓 버퍼에 헤더가 남아 있게 된다.
- Tiny는 헤더를 거의 안 쓰더라도 끝까지 읽고 지나가야 한다.

---

## 6. `parse_uri`: URI를 실제 자원으로 바꾸기

### `176-178`

- `uri`를 보고 정적/동적 여부를 판단할 준비를 한다.
- `ptr`는 `?` 위치를 찾는 데 사용된다.

### `180-187`: 정적 콘텐츠 경로

```c
if (!strstr(uri, "cgi-bin")) {
    strcpy(cgiargs, "");
    strcpy(filename, ".");
    strcat(filename, uri);
    if (uri[strlen(uri)-1] == '/')
        strcat(filename, "home.html");
    return 1;
}
```

설명:

- URI에 `cgi-bin`이 없으면 정적 콘텐츠로 본다.
- CGI 인자는 없으므로 빈 문자열로 둔다.
- `.`를 붙여 현재 디렉터리 기준 경로로 만든다.

예:

- `/home.html` -> `./home.html`
- `/` -> `./` 뒤에 `home.html`을 붙여 `./home.html`

### `189-200`: 동적 콘텐츠 경로

```c
ptr = index(uri, '?');
if (ptr) {
    strcpy(cgiargs, ptr+1);
    *ptr = '\0';
}
...
strcpy(filename, ".");
strcat(filename, uri);
return 0;
```

설명:

- `?`를 기준으로 앞은 실행 파일 경로, 뒤는 쿼리 문자열로 나눈다.
- 예를 들어 `/cgi-bin/adder?x=1&y=2`라면:
  - 실행 파일: `./cgi-bin/adder`
  - 인자: `x=1&y=2`

공부 포인트:

- URL 전체가 CGI 프로그램으로 넘어가는 게 아니라
- 쿼리 문자열 부분만 별도로 잘라서 환경변수로 넘긴다.

---

## 7. `serve_static`: 파일을 그대로 응답하기

### `209-215`

```c
int srcfd;
char *srcp, filetype[MAXLINE], buf[MAXBUF];
get_filetype(filename, filetype);
```

여기서는 정적 파일 응답에 필요한 준비를 한다.

- `srcfd`: 파일 디스크립터
- `srcp`: `mmap`된 메모리 시작 주소
- `filetype`: MIME 타입
- `buf`: 응답 헤더 조립용 버퍼

### `218-223`

```c
sprintf(buf, "HTTP/1.0 200 OK\r\n");
sprintf(buf, "%sServer: Tiny Web Server\r\n", buf);
sprintf(buf, "%sConnection: close\r\n", buf);
sprintf(buf, "%sContent-length: %d\r\n", buf, filesize);
sprintf(buf, "%sContent-type: %s\r\n\r\n", buf, filetype);
Rio_writen(fd, buf, strlen(buf));
```

이 부분은 HTTP 응답 헤더를 만드는 코드다.

만들어지는 형태:

```http
HTTP/1.0 200 OK
Server: Tiny Web Server
Connection: close
Content-length: ...
Content-type: ...

```

중요한 점:

- 마지막의 빈 줄 `\r\n\r\n`이 헤더 끝을 의미한다.

### `228-232`

```c
srcfd = Open(filename, O_RDONLY, 0);
srcp = Mmap(0, filesize, PROT_READ, MAP_PRIVATE, srcfd, 0);
Close(srcfd);
Rio_writen(fd, srcp, filesize);
Munmap(srcp, filesize);
```

설명:

1. 파일을 읽기 전용으로 연다.
2. 파일 내용을 메모리에 매핑한다.
3. 파일 디스크립터는 닫는다.
4. 메모리에 올라온 내용을 소켓에 쓴다.
5. 매핑을 해제한다.

핵심 포인트:

- 정적 파일 응답은 결국 "파일 내용을 읽어서 소켓에 보내는 일"이다.
- Tiny는 그걸 `mmap`으로 간단하게 구현했다.

---

## 8. `get_filetype`: MIME 타입 판별

### `239-251`

이 함수는 파일명 문자열에 확장자가 들어 있는지 보고 MIME 타입을 정한다.

예:

- `.html` -> `text/html`
- `.gif` -> `image/gif`
- `.png` -> `image/png`
- `.jpg` -> `image/jpeg`

왜 필요할까:

- 브라우저는 `Content-type`을 보고 응답을 어떻게 표시할지 결정한다.
- 예를 들어 HTML은 문서로 렌더링하고, JPEG는 이미지로 렌더링한다.

---

## 9. `serve_dynamic`: CGI 실행해서 응답 만들기

### `265-273`

```c
sprintf(buf, "HTTP/1.0 200 OK\r\n");
Rio_writen(fd, buf, strlen(buf));
sprintf(buf, "Server: Tiny Web Server\r\n");
Rio_writen(fd, buf, strlen(buf));
```

부모 프로세스가 먼저 기본 응답 헤더 일부를 보낸다.

공부 포인트:

- 이후의 상세 헤더와 본문은 CGI 프로그램이 직접 출력할 수 있다.

### `275-285`

```c
if (Fork() == 0) {
    setenv("QUERY_STRING", cgiargs, 1);
    Dup2(fd, STDOUT_FILENO);
    Execve(filename, emptylist, environ);
}
```

이 부분이 Tiny에서 가장 운영체제스러운 부분이다.

한 줄씩 의미를 보면:

- `Fork() == 0`
  - 현재 코드가 자식 프로세스에서 실행 중이라는 뜻
- `setenv("QUERY_STRING", cgiargs, 1)`
  - CGI 프로그램이 쿼리 문자열을 환경변수로 읽을 수 있게 함
- `Dup2(fd, STDOUT_FILENO)`
  - 표준 출력을 클라이언트 소켓으로 바꿈
- `Execve(filename, emptylist, environ)`
  - 현재 자식 프로세스를 CGI 프로그램으로 교체

핵심 이해:

- CGI 프로그램은 그냥 표준 출력으로 결과를 쓰기만 하면 된다.
- 그 출력이 결국 네트워크 소켓으로 가므로 브라우저가 받게 된다.

### `286`

```c
Wait(NULL);
```

부모 프로세스는 자식이 끝날 때까지 기다린다.

왜 필요한가:

- 자식 프로세스를 회수하지 않으면 좀비 프로세스가 생길 수 있다.

---

## 10. 이 파일에서 특히 이해해야 하는 연결 고리

### 1. `main -> doit`

- 서버는 연결을 받기만 하고, 실제 요청 처리는 `doit`가 맡는다.

### 2. `doit -> parse_uri`

- 요청 URI를 실제 파일 경로 또는 CGI 실행 경로로 바꾼다.

### 3. `doit -> stat`

- 실제 자원이 존재하는지, 권한은 맞는지 미리 확인한다.

### 4. `doit -> serve_static / serve_dynamic`

- 정적이면 파일을 직접 보내고
- 동적이면 자식 프로세스에서 CGI를 실행한다.

### 5. `serve_dynamic -> Dup2`

- "프로그램의 표준 출력"과 "네트워크 소켓"이 연결되는 순간이다.
- CGI 동작 원리의 핵심이다.

---

## 11. 줄단위로 읽을 때 꼭 체크할 질문

원본을 다시 보면서 아래 질문에 답해보면 이해가 많이 깊어진다.

1. Tiny는 어디서부터 HTTP 요청을 읽기 시작하는가?
2. 요청 첫 줄에서 어떤 정보 3개를 뽑아내는가?
3. 정적 요청과 동적 요청을 가르는 기준은 무엇인가?
4. 왜 정적 파일은 read 권한, CGI는 execute 권한을 보는가?
5. 왜 CGI 프로그램은 소켓 코드를 몰라도 브라우저에 응답할 수 있는가?

---

## 12. 마지막 요약

`tiny.c`를 줄단위로 읽을 때 가장 중요한 핵심은 아래 세 가지다.

1. `doit`가 요청 전체 흐름을 통제한다.
2. 정적 응답은 파일을 읽어 소켓에 쓰는 과정이다.
3. 동적 응답은 CGI 프로그램의 표준 출력을 소켓에 연결하는 과정이다.

이 세 줄기가 머릿속에 잡히면 Tiny의 나머지 코드는 자연스럽게 읽힌다.
