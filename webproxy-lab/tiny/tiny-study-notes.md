# Tiny (`tiny.c`) 공부 정리

## 1. Tiny는 어떤 프로그램인가?

`tiny.c`는 CS:APP에서 제공하는 아주 작은 교육용 웹 서버다.

핵심 특징:

- 반복형(iterative) 서버다. 한 번에 요청 하나만 처리한다.
- `GET` 메서드만 지원한다.
- 정적 콘텐츠와 동적 콘텐츠를 모두 다룬다.
- HTTP/1.0 스타일로 동작하며 응답 후 연결을 닫는다.

이 파일이 좋은 이유는 웹 서버의 핵심 흐름이 매우 짧은 코드 안에 들어 있기 때문이다.

## 2. 전체 흐름 한눈에 보기

프로그램의 큰 흐름은 아래처럼 보면 된다.

```text
main
  -> listen 소켓 생성
  -> 클라이언트 accept
  -> doit(connfd)
       -> 요청 라인 읽기
       -> 메서드 확인
       -> 나머지 헤더 읽기
       -> URI 파싱
       -> 파일 정보 확인(stat)
       -> 정적/동적 분기
            -> serve_static
            -> serve_dynamic
  -> 연결 종료
  -> 반복
```

## 3. 함수별 역할 정리

### `main` (`tiny.c:27`)

역할:

- 서버의 시작점
- 포트를 열고 클라이언트 연결을 계속 기다림
- 연결이 들어오면 `doit`로 요청 1개를 처리하고 소켓을 닫음

핵심 포인트:

- `Open_listenfd(argv[1])`로 리슨 소켓을 만든다.
- `Accept(...)`로 클라이언트 연결을 받는다.
- `Getnameinfo(...)`로 접속한 클라이언트 정보를 출력한다.
- 반복형 서버라서 어떤 요청이 오래 걸리면 다음 요청은 기다려야 한다.

기억할 것:

- `listenfd`: 연결을 기다리는 소켓
- `connfd`: 실제 클라이언트와 통신하는 소켓

### `doit` (`tiny.c:65`)

역할:

- HTTP 요청 1건을 실제로 처리하는 핵심 함수

동작 순서:

1. `Rio_readinitb`로 소켓에 버퍼를 연결한다.
2. `Rio_readlineb`로 요청 첫 줄을 읽는다.
3. `sscanf`로 `method`, `uri`, `version`을 분리한다.
4. `GET`이 아니면 `501 Not Implemented`를 보낸다.
5. `read_requesthdrs`로 나머지 헤더를 읽고 버린다.
6. `parse_uri`로 정적/동적 여부를 판별한다.
7. `stat`으로 파일 존재 여부와 권한을 확인한다.
8. 정적이면 `serve_static`, 동적이면 `serve_dynamic`을 호출한다.

왜 중요하냐면:

- `tiny.c`의 중심 제어 흐름이 거의 전부 이 함수 안에 들어 있다.
- 이 함수만 제대로 이해해도 Tiny의 구조를 거의 이해한 셈이다.

### `read_requesthdrs` (`tiny.c:156`)

역할:

- 요청 헤더를 빈 줄이 나올 때까지 읽는다.

중요한 점:

- HTTP에서 헤더의 끝은 빈 줄 `\r\n`이다.
- Tiny는 헤더를 읽긴 하지만 실제로는 거의 활용하지 않는다.

공부 포인트:

- 현실의 서버는 `Host`, `Connection`, `Content-Length`, `User-Agent` 같은 헤더를 많이 사용한다.
- Tiny는 구조를 보여주기 위한 최소 구현이다.

### `parse_uri` (`tiny.c:176`)

역할:

- URI를 실제 파일 경로와 CGI 인자로 분리한다.
- 정적 콘텐츠면 `1`, 동적 콘텐츠면 `0`을 반환한다.

판별 규칙:

- URI에 `"cgi-bin"`이 없으면 정적 콘텐츠
- URI에 `"cgi-bin"`이 있으면 동적 콘텐츠

예시:

- `/` -> `./home.html`
- `/home.html` -> `./home.html`
- `/cgi-bin/adder?x=1&y=2` -> `filename="./cgi-bin/adder"`, `cgiargs="x=1&y=2"`

중요한 디테일:

- URI가 `/`로 끝나면 기본 파일로 `home.html`을 붙인다.

### `clienterror` (`tiny.c:130`)

역할:

- 클라이언트에게 에러 응답을 만든 뒤 전송한다.

하는 일:

- HTML body를 직접 만든다.
- 상태 줄과 헤더를 만든다.
- 마지막으로 body를 소켓에 쓴다.

이 코드에서 나오는 에러:

- `404 Not Found`
- `403 Forbidden`
- `501 Not Implemented`

공부 포인트:

- HTTP 에러도 결국은 텍스트 응답을 만들어 보내는 것이다.

### `serve_static` (`tiny.c:209`)

역할:

- 정적 파일을 읽어서 그대로 클라이언트에게 보낸다.

동작 순서:

1. `get_filetype`으로 MIME 타입을 결정한다.
2. 응답 헤더를 만든다.
3. 파일을 연다.
4. `mmap`으로 파일을 메모리에 매핑한다.
5. `Rio_writen`으로 파일 내용을 소켓에 보낸다.
6. `Munmap`으로 매핑을 해제한다.

왜 `mmap`을 쓰는가:

- 파일 내용을 메모리처럼 다룰 수 있다.
- 예제 코드가 짧고 깔끔해진다.

보내는 주요 헤더:

- `HTTP/1.0 200 OK`
- `Server: Tiny Web Server`
- `Connection: close`
- `Content-length`
- `Content-type`

### `get_filetype` (`tiny.c:239`)

역할:

- 파일 확장자를 보고 MIME 타입을 고른다.

현재 코드 기준 매핑:

- `.html` -> `text/html`
- `.gif` -> `image/gif`
- `.png` -> `image/png`
- `.jpg` -> `image/jpeg`
- 그 외 -> `text/plain`

공부 포인트:

- 브라우저가 응답을 어떻게 해석할지는 `Content-type`에 크게 좌우된다.

### `serve_dynamic` (`tiny.c:265`)

역할:

- CGI 프로그램을 실행해서 그 출력 결과를 클라이언트로 보낸다.

동작 순서:

1. 부모 프로세스가 먼저 `200 OK`와 서버 헤더 일부를 보낸다.
2. `Fork()`로 자식 프로세스를 만든다.
3. 자식 프로세스는:
   - `QUERY_STRING` 환경변수를 설정하고
   - `Dup2(fd, STDOUT_FILENO)`로 표준 출력을 소켓으로 바꾸고
   - `Execve`로 CGI 프로그램을 실행한다.
4. 부모 프로세스는 `Wait(NULL)`로 자식 종료를 기다린다.

핵심 이해:

- CGI 프로그램은 소켓을 직접 몰라도 된다.
- 그냥 `printf`로 표준 출력에 쓰면 된다.
- 표준 출력이 이미 클라이언트 소켓으로 연결되어 있기 때문이다.

## 4. 정적 콘텐츠와 동적 콘텐츠 차이

### 정적 콘텐츠

의미:

- 서버가 파일을 그대로 읽어서 보낸다.

이 디렉터리의 예:

- `home.html`
- `godzilla.gif`
- `godzilla.jpg`

예시 요청:

```bash
curl -i http://localhost:8000/
```

### 동적 콘텐츠

의미:

- 서버가 프로그램을 실행하고, 프로그램이 응답을 만들어낸다.

이 디렉터리의 예:

- `cgi-bin/adder`

예시 요청:

```bash
curl -i "http://localhost:8000/cgi-bin/adder?x=1&y=2"
```

## 5. 꼭 짚고 넘어갈 시스템 개념

### 파일 디스크립터

- `listenfd`: 서버가 연결을 기다리는 소켓
- `connfd`: 특정 클라이언트와 통신하는 소켓

Tiny는 결국 이 파일 디스크립터를 중심으로 동작한다.

### Robust I/O

사용 함수:

- `Rio_readinitb`
- `Rio_readlineb`
- `Rio_writen`

의미:

- 단순 `read`, `write`보다 다루기 편한 래퍼다.
- 네트워크 프로그래밍에서 안정적으로 입출력을 처리하게 도와준다.

### `stat`

`stat(filename, &sbuf)`로 확인하는 것:

- 파일이 존재하는지
- 일반 파일인지
- 크기가 얼마인지
- 권한이 어떤지

### 권한 검사

정적 파일:

- 일반 파일이어야 함
- 읽기 권한이 있어야 함

동적 파일:

- 일반 파일이어야 함
- 실행 권한이 있어야 함

### `fork + execve`

의미:

- `fork`: 현재 프로세스를 복제해서 자식 생성
- `execve`: 자식 프로세스를 다른 프로그램으로 교체

Tiny에서는 CGI를 실행할 때 이 패턴을 쓴다.

### `dup2`

`Dup2(fd, STDOUT_FILENO)`의 의미:

- 표준 출력이 클라이언트 소켓을 가리키게 만든다.

그래서 CGI 프로그램이 `printf`한 내용이 브라우저로 전달된다.

## 6. 요청 하나가 처리되는 예시

브라우저가 아래 요청을 보낸다고 가정하자.

```http
GET /home.html HTTP/1.1
Host: localhost:8000
User-Agent: curl/8.x

```

그러면 Tiny는 대략 이렇게 동작한다.

1. `doit`가 첫 줄을 읽는다.
2. `GET`, `/home.html`, `HTTP/1.1`로 분리한다.
3. 나머지 헤더를 `read_requesthdrs`가 소비한다.
4. `parse_uri`가 `./home.html`로 변환한다.
5. `stat`이 파일 존재 여부와 권한을 확인한다.
6. `serve_static`이 응답 헤더와 파일 본문을 보낸다.
7. 연결을 닫는다.

## 7. Tiny의 한계

이 코드는 의도적으로 단순하다. 그래서 다음 한계가 있다.

- 한 번에 요청 하나만 처리한다.
- `GET`만 지원한다.
- 대부분의 HTTP 헤더를 무시한다.
- 응답 후 연결을 닫는다.
- MIME 타입 처리가 제한적이다.
- 보안적으로 강하지 않다.
- URI 파싱이 매우 단순하다.

이건 실패가 아니라 교육용 예제의 특징이다.

## 8. 공부할 때 추천 순서

추천 읽기 순서:

1. `main`
2. `doit`
3. `parse_uri`
4. `serve_static`
5. `serve_dynamic`
6. `cgi-bin/adder.c`

읽으면서 스스로 답해볼 질문:

1. 소켓은 어디서 만들어지는가?
2. 정적/동적 분기는 언제 결정되는가?
3. `stat`을 왜 먼저 호출하는가?
4. CGI 실행에 왜 `fork`가 필요한가?
5. `Dup2(fd, STDOUT_FILENO)`가 왜 브라우저 출력을 가능하게 하는가?

## 9. 직접 해볼 만한 연습

추천 연습:

1. `.css`나 `.js` MIME 타입을 추가해보기
2. 기본 파일을 `home.html`에서 `index.html`로 바꿔보기
3. `method`, `uri`, `filename` 로그 더 찍어보기
4. `POST` 요청을 보내고 왜 실패하는지 확인해보기
5. `serve_static`와 `serve_dynamic`의 공통점과 차이점 정리해보기

## 10. 실행 및 테스트

빌드:

```bash
make
```

실행:

```bash
./tiny 8000
```

정적 콘텐츠 테스트:

```bash
curl -i http://localhost:8000/
curl -i http://localhost:8000/home.html
```

동적 콘텐츠 테스트:

```bash
curl -i "http://localhost:8000/cgi-bin/adder?x=1&y=2"
```

## 11. 한 줄 요약

`tiny.c`는 소켓으로 요청을 받고, HTTP 요청을 해석하고, URI를 실제 자원으로 바꾼 뒤, 파일 또는 CGI 프로그램의 출력을 클라이언트에게 돌려주는 과정을 가장 작고 선명하게 보여주는 웹 서버 예제다.
