#include "config/ConfigParser.hpp"
#include "server/Server.hpp"
#include "Logger.hpp"
#include <csignal>
#include <iostream>

static volatile std::sig_atomic_t	g_isStopped = 0;

static void	stop(int) {
	g_isStopped = 1;
}

int	main(int argc, char **argv) {
	if (argc != 2) {
		std::cerr << "Usage: ./webserv <configuration file>" << std::endl;
		return 1;
	}
	std::signal(SIGINT, stop);
	std::signal(SIGQUIT, stop);
	std::signal(SIGPIPE, SIG_IGN);	// a client that left is seen by send
	try {
		ConfigParser	parser(argv[1]);
		Server			server(parser.parse());

		server.run(g_isStopped);
	}
	catch (const std::exception &error) {
		Logger::log(Logger::ERROR, error.what());
		return 1;
	}
	return 0;
}
