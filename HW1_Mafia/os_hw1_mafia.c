#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <stdlib.h>

int parsePid(char *buffer);
int pidList[200];
int mafiaList[200];
int mafia = 0, citizen = 0, cnt = 0;
void readConfession(const char *filename);

int main()
{
    int pid = fork(); // 자식 프로세스 생성 
    if (pid == 0){
        execl("./linuxtown_class", "./linuxtown_class", NULL); // 프로그램 실행 
        perror("execl");
        exit(1);
    }
    else if (pid > 0){
        // 부모 프로세스
        sleep(5); // linuxtown_class1에서 프로세스들의 실행이 끝나도록 5초 대기
        FILE *fp;
        char buffer[1024];

        // "ps | grep linuxtown_class" 명령어 실행
        // 쉘 명령어 또한 실행 파일이므로 popen이 가능하다.
        // ps의 결과는 fp에 저장됨.
        fp = popen("ps|grep linuxtown_class", "r");
        if (fp == NULL)
        {
            perror("popen() failed!");
            return 1;
        }

        // 명령어의 실행 결과를 fp에서 한 줄씩 읽어와서 처리
        while (fgets(buffer, sizeof(buffer), fp) != NULL)
        {
            int pid = parsePid(buffer);
            kill(pid, 10);
            pidList[cnt++] = pid;
        }
        // 텍스트 파일의 쓰기가 끝날 때 까지 대기
        sleep(5);
        readConfession("confession.txt");
        printf("mafia = %d\n", mafia);
        printf("citizen = %d\n", citizen);
        printf("=== mafia list ===\n\n");
        for (int i = 0; i < mafia; i++)
        printf("%d\n", mafiaList[i]);
        pclose(fp);
        // 5초후 종료
        sleep(5);
        return 0;
    }
}

int parsePid(char *buffer)
    {
    int pid, flag = 1;
    char *token;
    // buffer에서 공백을 기준으로 문자열을 찾는다.
    token = strtok(buffer, " ");
    while (token != NULL)
    {
        flag = 1; // flag를 통해 PID가 숫자인지 확인한다.
        // PID가 숫자인지 확인
        for (int i = 0; i < strlen(token); i++)
        if (!isdigit(token[i]))
        flag = 0;
        if (flag == 1)
        {
        // PID를 정수로 변환하여 반환
        pid = atoi(token);
        break;
        }
        token = strtok(NULL, " ");
    }
    return pid;
}

void readConfession(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (fp == NULL)
    {
        perror("Error opening file");
        exit(EXIT_FAILURE);
    }
    char buffer[1024];
    int pid_idx = 0;

    while (fgets(buffer, sizeof(buffer), fp) != NULL)
    {
        // confession.txt 파일을 한 줄 씩 읽는다. 첫 글자만 판단하면 마피아인지 시민인 알 수 있다.
        if (buffer[0] == '!')
            mafiaList[mafia++] = pidList[pid_idx];
        else
            citizen++;
        pid_idx++;
    }
}