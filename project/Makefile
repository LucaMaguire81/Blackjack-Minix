PROG = proj

VPATH = .:model:view:controller:../labs/lab3:../labs/lab4:../labs/lab5

SRCS = main.c \
       game.c \
       game_mp.c \
       deck.c \
       player.c \
       dealer.c \
       video_display.c \
       game_controller.c \
       game_controller_mp.c \
       keyboard_handler.c \
       mouse_handler.c \
       serial_port.c \
       serial_protocol.c \
       multiplayer_handler.c \
       kbc.c \
       mouse.c \
       video_gr.c

CFLAGS += -I model/include -I view/include -I controller/include
CFLAGS += -I ../labs/lab3 -I ../labs/lab4 -I ../labs/lab5

DPADD += ../labs/lab2/libtimer.a ${LIBLCF}
LDADD += ../labs/lab2/libtimer.a -llcf

.include <minix.lcom.mk>
