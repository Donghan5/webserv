NAME		= webserv
CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98 -Iincludes -MMD -MP

SRCS		= srcs/main.cpp \
			srcs/Logger.cpp \
			srcs/Utils.cpp \
			srcs/config/Config.cpp \
			srcs/config/ConfigParser.cpp \
			srcs/http/CgiProcess.cpp \
			srcs/http/HttpRequest.cpp \
			srcs/http/HttpResponse.cpp \
			srcs/http/MimeTypes.cpp \
			srcs/http/RequestHandler.cpp \
			srcs/http/RequestParser.cpp \
			srcs/http/Url.cpp \
			srcs/server/Connection.cpp \
			srcs/server/EventLoop.cpp \
			srcs/server/Server.cpp
OBJS		= $(SRCS:srcs/%.cpp=objs/%.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

objs/%.o: srcs/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf objs

fclean: clean
	rm -f $(NAME)

re: fclean
	$(MAKE) all

-include $(OBJS:.o=.d)

.PHONY: all clean fclean re
