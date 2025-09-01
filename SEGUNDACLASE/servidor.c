#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <process.h>   // _beginthread

#pragma comment(lib, "ws2_32.lib")

#define PORT 9200
#define BUFFER_SIZE 1024

// Credenciales válidas (ID y PASS de 8 bits)
#define VALID_ID 100
#define VALID_PASS 200

void send_file(SOCKET client_fd, const char *filename) {
    char buffer[BUFFER_SIZE];
    FILE *fp = fopen(filename, "rb");

    if (fp == NULL) {
        const char *msg = "ERROR: Archivo no encontrado";
        send(client_fd, msg, strlen(msg), 0);
        printf("Archivo no encontrado: %s\n", filename);
        return;
    }

    // Confirmación al cliente
    const char *okmsg = "FILE";
    send(client_fd, okmsg, strlen(okmsg), 0);

    // Enviar contenido en bloques
    int bytes_read;
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        send(client_fd, buffer, bytes_read, 0);
    }

    fclose(fp);
    printf("Archivo %s enviado con éxito.\n", filename);
}

void client_handler(void *socket_desc) {
    SOCKET client_fd = *(SOCKET*)socket_desc;
    free(socket_desc);

    char buffer[BUFFER_SIZE];
    char reply[BUFFER_SIZE];

    printf("Cliente conectado. Esperando autenticación...\n");

    // --- AUTENTICACIÓN ---
    unsigned char credentials[2]; 
    int recv_size = recv(client_fd, (char*)credentials, 2, 0);
    if (recv_size != 2) {
        printf("Error al recibir credenciales.\n");
        closesocket(client_fd);
        _endthread();
        return;
    }

    printf("ID recibido: %d, PASS recibido: %d\n", credentials[0], credentials[1]);

    if (credentials[0] == VALID_ID && credentials[1] == VALID_PASS) {
        const char *msg = "OK";
        send(client_fd, msg, strlen(msg), 0);
        printf("Autenticación exitosa.\n");
    } else {
        const char *msg = "ERROR";
        send(client_fd, msg, strlen(msg), 0);
        printf("Autenticación fallida. Cerrando conexión.\n");
        closesocket(client_fd);
        _endthread();
        return;
    }

    // --- CHAT / PETICIÓN DE ARCHIVOS ---
    int read_size;
    while (1) {
        read_size = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
        if (read_size <= 0) {
            printf("Cliente desconectado.\n");
            break;
        }
        buffer[read_size] = '\0';

        // Revisar si es petición de archivo
        if (strncmp(buffer, "GET ", 4) == 0) {
            char *filename = buffer + 4; // después de "GET "
            printf("Cliente solicitó archivo: %s\n", filename);
            send_file(client_fd, filename);
            continue;
        }

        printf("Cliente dice: %s\n", buffer);

        if (strcmp(buffer, "salir") == 0) {
            printf("El cliente cerró la conexión.\n");
            break;
        }

        // Respuesta simple del servidor
        printf("Tú: ");
        fgets(reply, BUFFER_SIZE, stdin);
        reply[strcspn(reply, "\n")] = 0;

        send(client_fd, reply, strlen(reply), 0);

        if (strcmp(reply, "salir") == 0) {
            printf("Cerrando conexión.\n");
            break;
        }
    }

    closesocket(client_fd);
    _endthread();
}

int main() {
    WSADATA wsa;
    SOCKET server_fd, *new_sock;
    struct sockaddr_in server, client;
    int c;

    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        printf("Error en WSAStartup: %d\n", WSAGetLastError());
        return 1;
    }

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == INVALID_SOCKET) {
        printf("Error en socket(): %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    server.sin_family = AF_INET;
    server.sin_addr.s_addr = inet_addr("127.0.0.1");
    server.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&server, sizeof(server)) == SOCKET_ERROR) {
        printf("Error en bind(): %d\n", WSAGetLastError());
        closesocket(server_fd);
        WSACleanup();
        return 1;
    }

    if (listen(server_fd, 10) == SOCKET_ERROR) {
        printf("Error en listen(): %d\n", WSAGetLastError());
        closesocket(server_fd);
        WSACleanup();
        return 1;
    }

    printf("Servidor escuchando en puerto %d...\n", PORT);

    c = sizeof(struct sockaddr_in);
    while (1) {
        SOCKET client_fd = accept(server_fd, (struct sockaddr *)&client, &c);
        if (client_fd == INVALID_SOCKET) {
            printf("Error en accept(): %d\n", WSAGetLastError());
            continue;
        }

        printf("Nueva conexión aceptada.\n");

        new_sock = malloc(sizeof(SOCKET));
        *new_sock = client_fd;
        _beginthread(client_handler, 0, (void*)new_sock);
    }

    closesocket(server_fd);
    WSACleanup();

    return 0;
}
