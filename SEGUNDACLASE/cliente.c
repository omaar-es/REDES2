#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

#define SERVER_PORT 9200
#define BUFFER_SIZE 1024

int main() {
    WSADATA wsa;
    SOCKET sockfd;
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];
    char message[BUFFER_SIZE];

    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        printf("Error al inicializar Winsock. Código: %d\n", WSAGetLastError());
        return 1;
    }

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == INVALID_SOCKET) {
        printf("Error al crear socket. Código: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        printf("Error al conectar con el servidor. Código: %d\n", WSAGetLastError());
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }

    printf("Conectado al servidor. Iniciando autenticación...\n");

    // --- AUTENTICACIÓN ---
    unsigned char credentials[2];
    printf("Introduce ID (0-255): ");
    scanf("%hhu", &credentials[0]);
    printf("Introduce PASS (0-255): ");
    scanf("%hhu", &credentials[1]);
    getchar();

    send(sockfd, (char*)credentials, 2, 0);

    int recv_size = recv(sockfd, buffer, BUFFER_SIZE - 1, 0);
    if (recv_size <= 0) {
        printf("Error al recibir respuesta de autenticación.\n");
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }
    buffer[recv_size] = '\0';

    if (strcmp(buffer, "OK") != 0) {
        printf("Autenticación fallida.\n");
        closesocket(sockfd);
        WSACleanup();
        return 0;
    }

    printf("Autenticación exitosa. Ahora puedes chatear o pedir archivos con 'GET nombre.txt'.\n");

    // --- CHAT / ARCHIVOS ---
    while (1) {
        printf("Tú: ");
        fgets(message, BUFFER_SIZE, stdin);
        message[strcspn(message, "\n")] = 0;

        send(sockfd, message, strlen(message), 0);

        if (strcmp(message, "salir") == 0) {
            printf("Cerrando conexión.\n");
            break;
        }

        int recv_size2 = recv(sockfd, buffer, BUFFER_SIZE - 1, 0);
        if (recv_size2 <= 0) {
            printf("Servidor desconectado.\n");
            break;
        }
        buffer[recv_size2] = '\0';

        // Si la respuesta es un archivo
        if (strcmp(buffer, "FILE") == 0) {
            // Crear archivo local
            char *filename = message + 4; // después de "GET "
            FILE *fp = fopen(filename, "wb");
            if (!fp) {
                printf("Error al crear archivo local.\n");
                continue;
            }

            printf("Descargando archivo '%s'...\n", filename);

            // Recibir contenido hasta que el servidor cierre envío
            while ((recv_size2 = recv(sockfd, buffer, BUFFER_SIZE, 0)) > 0) {
                fwrite(buffer, 1, recv_size2, fp);
                if (recv_size2 < BUFFER_SIZE) break; // fin
            }

            fclose(fp);
            printf("Archivo descargado correctamente como '%s'.\n", filename);
            continue;
        }

        printf("Servidor: %s\n", buffer);

        if (strcmp(buffer, "salir") == 0) {
            printf("El servidor cerró la conexión.\n");
            break;
        }
    }

    closesocket(sockfd);
    WSACleanup();

    return 0;
}
