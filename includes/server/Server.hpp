#ifndef SERVER_HPP
#define SERVER_HPP

#include "config/Config.hpp"
#include "server/Connection.hpp"
#include "server/EventLoop.hpp"
#include <csignal>
#include <list>
#include <map>

/*
	Opens the listening sockets and owns the connections of all clients.
*/
class Server: public EventHandler {
	private:
		const HttpConfig		_config;
		EventLoop				_loop;
		std::map<int, int>		_ports;	// listening socket -> port
		std::list<Connection *>	_connections;

		Server(const Server &rightSide);
		Server	&operator=(const Server &rightSide);

		void	listenOn(const std::string &host, int port);
		void	closeSockets(void);
		void	removeClosedConnections(void);

	public:
		Server(const HttpConfig &config);
		~Server();

		void	run(const volatile std::sig_atomic_t &isStopped);
		void	onEvent(int fd);
};

#endif
