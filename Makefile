#Grupo SD-24
#Danilo Kovalchuk nº61850
#Miguel Neves nº61819
#Chaquil Lewis nº58812

# Diretórias
INCLUDE_DIR = include
SOURCE_DIR  = source
OBJECT_DIR  = object
LIB_DIR     = lib
BINARY_DIR  = binary

# Compilador e flags
CC = gcc
CFLAGS = -Wall -I$(INCLUDE_DIR) -I$(SOURCE_DIR)
LDFLAGS = -L$(LIB_DIR)

# Ficheiros fonte
CLIENT_STUB_SRC = $(SOURCE_DIR)/client_stub.c
NETWORK_CLIENT_SRC = $(SOURCE_DIR)/network_client.c
LIST_CLIENT_SRC = $(SOURCE_DIR)/list_client.c
LIST_SKEL_SRC = $(SOURCE_DIR)/list_skel.c
NETWORK_SERVER_SRC = $(SOURCE_DIR)/network_server.c
LIST_SERVER_SRC = $(SOURCE_DIR)/list_server.c
MESSAGE_PRIVATE_SRC = $(SOURCE_DIR)/message-private.c
PROTO_SRC = $(SOURCE_DIR)/sdmessage.pb-c.c

# Ficheiros objeto
CLIENT_STUB_OBJ = $(OBJECT_DIR)/client_stub.o
NETWORK_CLIENT_OBJ = $(OBJECT_DIR)/network_client.o
LIST_CLIENT_OBJ = $(OBJECT_DIR)/list_client.o
LIST_SKEL_OBJ = $(OBJECT_DIR)/list_skel.o
NETWORK_SERVER_OBJ = $(OBJECT_DIR)/network_server.o
LIST_SERVER_OBJ = $(OBJECT_DIR)/list_server.o
MESSAGE_PRIVATE_OBJ = $(OBJECT_DIR)/message-private.o
PROTO_OBJ = $(OBJECT_DIR)/sdmessage.pb-c.o

# Biblioteca estática 
LIBLIST = $(LIB_DIR)/liblist.a

# Executáveis
CLIENT_BIN = $(BINARY_DIR)/list_client
SERVER_BIN = $(BINARY_DIR)/list_server


# Targets principais
all: $(LIBLIST) $(PROTO_SRC) $(CLIENT_BIN) $(SERVER_BIN)

# Geração automática de sdmessage.pb-c.c 
$(PROTO_SRC): sdmessage.proto
	protoc-c --c_out=$(SOURCE_DIR) --proto_path=. sdmessage.proto
	rm -f $(SOURCE_DIR)/sdmessage.pb-c.h

# Biblioteca já pré-compilada
$(LIBLIST):
	@echo "Assumindo que liblist.a já existe em $(LIB_DIR)"

# Compilação genérica dos objetos
$(OBJECT_DIR)/%.o: $(SOURCE_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Cliente
$(CLIENT_BIN): $(CLIENT_STUB_OBJ) $(NETWORK_CLIENT_OBJ) $(LIST_CLIENT_OBJ) $(PROTO_OBJ) $(MESSAGE_PRIVATE_OBJ)
	$(CC) $(CFLAGS) -o $(CLIENT_BIN) \
		$(CLIENT_STUB_OBJ) $(NETWORK_CLIENT_OBJ) $(LIST_CLIENT_OBJ) \
 		$(PROTO_OBJ) $(MESSAGE_PRIVATE_OBJ) $(LDFLAGS) \
		-Llib -llist -lprotobuf-c

# Servidor
$(SERVER_BIN): $(LIST_SKEL_OBJ) $(NETWORK_SERVER_OBJ) $(LIST_SERVER_OBJ) $(PROTO_OBJ) $(MESSAGE_PRIVATE_OBJ)
	$(CC) $(CFLAGS) -o $(SERVER_BIN) \
		$(LIST_SKEL_OBJ) $(NETWORK_SERVER_OBJ) $(LIST_SERVER_OBJ) \
		$(PROTO_OBJ) $(MESSAGE_PRIVATE_OBJ) $(LDFLAGS) \
		-Llib -llist -lprotobuf-c


# Limpeza
clean:
	rm -f $(OBJECT_DIR)/*.o
	rm -f $(BINARY_DIR)/*
	rm -f $(SOURCE_DIR)/sdmessage.pb-c.c

.PHONY: all clean
