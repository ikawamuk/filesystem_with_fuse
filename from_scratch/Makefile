NAME	=	fuse
CC		=	cc
CFLAGS	=	-Wall -Wextra -Werror -I$(INCDIR) -g -fsanitize=address,undefined

SRCDIR	=	src
SRC		=	$(wildcard $(SRCDIR)/*.c)

OBJDIR	=	obj
OBJ		=	$(patsubst $(SRCDIR)/%.c, $(OBJDIR)/%.o, $(SRC))

INCDIR	=	include

all: $(NAME)

$(NAME): $(OBJ)
	$(CC) $(CFLAG) $^ -o $@

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@mkdir -p $(OBJDIR)
	$(CC) $(CCFLAG) -c $< -o $@

clean:
	rm -rf $(OBJDIR)
	
fclean: clean
	rm -f $(NAME)

re: fclean
	$(MAKE) all

.PHONY: all clean fclean re
