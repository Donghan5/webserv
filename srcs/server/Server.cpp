#include "server/Server.hpp"
#include "Logger.hpp"
#include "Utils.hpp"
#include <cerrno>
#include <cstring>
#include <ctime>
#include <netdb.h>
#include <set>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

/*
	Servers with the same address share one socket, see HttpConfig::findServer.
*/
Server::Server(const HttpConfig &config): _config(config) {
	std::set<std::pair<std::string, int> >	opened;

	try {
		for (size_t i = 0; i < this->_config.servers.size(); i++) {
			const ServerConfig	&server = this->_config.servers[i];

			if (opened.insert(std::make_pair(server.host, server.port)).second)
				this->listenOn(server.host, server.port);
		}
	}
	catch (const std::exception &) {
		this->closeSockets();
		throw ;
	}
}

Server::~Server() {
	for (std::list<Connection *>::iterator it = this->_connections.begin();
		it != this->_connections.end(); ++it)
		delete *it;
	this->closeSockets();
}

void	Server::closeSockets(void) {
	for (std::map<int, int>::iterator it = this->_ports.begin(); it != this->_ports.end(); ++it)
		close(it->first);
}

void	Server::listenOn(const std::string &host, int port) {
	const std::string	address = host + ":" + Utils::toString(port);
	const int			enabled = 1;
	addrinfo			hints = addrinfo();
	addrinfo			*info;

	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(host.c_str(), Utils::toString(port).c_str(), &hints, &info) != 0)
		throw std::runtime_error("invalid address " + address);

	const int	fd = socket(info->ai_family, info->ai_socktype, info->ai_protocol);
	const bool	isListening = fd != -1
		&& setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled)) == 0
		&& bind(fd, info->ai_addr, info->ai_addrlen) == 0
		&& listen(fd, SOMAXCONN) == 0;

	freeaddrinfo(info);
	if (fd != -1)
		this->_ports[fd] = port;
	if (!isListening)
		throw std::runtime_error("cannot listen on " + address + ": " + std::strerror(errno));
	Utils::setNonBlocking(fd);
	this->_loop.watch(fd, EventLoop::READ, this);
	Logger::log(Logger::INFO, "listening on " + address);
}

/*
	Connections are only deleted between two rounds of events. A new client could
	otherwise get the descriptor of an old one that still has an event pending.
*/
void	Server::run(const volatile std::sig_atomic_t &isStopped) {
	while (!isStopped) {
		this->_loop.wait(1000);
		this->removeClosedConnections();
	}
	Logger::log(Logger::INFO, "server stopped");
}

void	Server::removeClosedConnections(void) {
	const time_t					now = std::time(NULL);
	std::list<Connection *>::iterator	it = this->_connections.begin();

	while (it != this->_connections.end()) {
		(*it)->checkTimeout(now);
		if ((*it)->isClosed()) {
			delete *it;
			it = this->_connections.erase(it);
		}
		else
			++it;
	}
}

/*
	A new client is waiting on a listening socket.
*/
void	Server::onEvent(int fd) {
	const int	client = accept(fd, NULL, NULL);

	if (client == -1)
		return ;
	try {
		Utils::setNonBlocking(client);
		this->_connections.push_back(NULL);
		this->_connections.back() = new Connection(client, this->_ports[fd], this->_config, this->_loop);
	}
	catch (const std::exception &error) {
		Logger::log(Logger::ERROR, error.what());
		if (!this->_connections.empty() && this->_connections.back() == NULL)
			this->_connections.pop_back();
		close(client);
	}
}
