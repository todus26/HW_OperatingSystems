#include <stdio.h> // 
#include <stdlib.h>
#include <unistd.h> //
#include <signal.h>
#include <string.h>
#include <sys/types.h> //
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/wait.h> //

#define MAX_PROCESS 300
#define BUFFER_SIZE 1024

int main() {
    FILE *fp;
    int status;
    char buffer[BUFFER_SIZE];
    pid_t pid;
    int mafia_count = 0;
    pid_t mafia_pids[MAX_PROCESS];
    struct stat st_before, st_after;

    // confession.txt 파일 초기화
    fp = fopen("confession.txt", "w");
    if (fp == NULL) {
        perror("confession.txt 파일 생성 실패");
        return 1;
    }
    fclose(fp);

    printf("리눅스 마을 마피아 찾기 시작...\n");

    // 1. linuxtown_class 파일 실행 (백그라운드로)
    pid = fork();
    if (pid < 0) {
        perror("fork 실패");
        return 1;
    } else if (pid == 0) {
        // 자식 프로세스에서 linuxtown_class 실행
        execl("./linuxtown_class", "linuxtown_class", NULL);
        perror("execl 실패");
        exit(1);
    }

    // 프로세스가 모두 생성될 때까지 잠시 대기
    printf("프로세스 생성 중... 잠시 기다려주세요.\n");
    sleep(2);

    // 2. 실행 결과(프로세스 목록) 획득
    FILE *cmd = popen("ps -ef | grep linuxtown_class | grep -v grep", "r");
    if (cmd == NULL) {
        perror("프로세스 목록 획득 실패");
        return 1;
    }

    printf("\n===== 프로세스 목록 =====\n");

    // 3 & 4. 각 줄 파싱하고 프로세스에 시그널 보내기
    while (fgets(buffer, BUFFER_SIZE, cmd) != NULL) {
        char *token;
        token = strtok(buffer, " \t");

        // 두 번째 토큰이 PID
        if (token != NULL) {
            token = strtok(NULL, " \t");
            if (token != NULL) {
                pid = atoi(token);
                if (pid > 0) {
                    printf("프로세스 %d 발견, 시그널 보내는 중...\n", pid);
                    
                    // confession.txt 파일 상태 확인 (시그널 전송 전)
                    stat("confession.txt", &st_before);
                    
                    // SIGUSR1 시그널 보내기
                    if (kill(pid, SIGUSR1) == 0) {
                        // 시그널 처리 시간 대기
                        usleep(100000);  // 0.1초
                        
                        // confession.txt 파일 상태 다시 확인 (시그널 전송 후)
                        stat("confession.txt", &st_after);
                        
                        // 파일 크기 변화 확인
                        if (st_after.st_size > st_before.st_size) {
                            mafia_pids[mafia_count++] = pid;
                            printf("마피아 발견: %d\n", pid);
                            
                            // 파일 내용 확인 (디버깅용)
                            fp = fopen("confession.txt", "r");
                            if (fp) {
                                char content[100] = {0};
                                fread(content, 1, 99, fp);
                                printf("  - confession.txt 내용: %s\n", content);
                                fclose(fp);
                                
                                // 파일 비우기
                                fp = fopen("confession.txt", "w");
                                fclose(fp);
                            }
                        }
                    } else {
                        printf("프로세스 %d에 시그널 전송 실패\n", pid);
                    }
                }
            }
        }
    }
    pclose(cmd);
   
    // 결과 출력
    printf("\n===== 결과 =====\n");
    printf("mafia = %d\n", mafia_count);
    printf("citizen = %d\n", 200 - mafia_count);
    printf("=== mafia list ===\n");
    for (int i = 0; i < mafia_count; i++) {
        printf("%d\n", mafia_pids[i]);
    }
   
    return 0;
}