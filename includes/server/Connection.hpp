#ifndef CONNECTION_HPP
#define CONNECTION_HPP

#include "config/Config.hpp"
#include "http/CgiProcess.hpp"
#include "http/HttpResponse.hpp"
#include "http/RequestParser.hpp"
#include "server/EventLoop.hpp"
#include <ctime>
#include <string>

/*
	One client, from the first byte of its request to the last byte of the answer:

	READING_REQUEST --> [RUNNING_SCRIPT] --> SENDING_RESPONSE --> [DISCARDING] --> CLOSED

	DISCARDING is only needed when the answer was sent before the whole request
	arrived, for example with 413. Closing the socket at that moment would reset
	the connection, and the client could miss the answer.
*/
class Connection: public EventHandler {
	private:
		enum State {
			READING_REQUEST,
			RUNNING_SCRIPT,
			SENDING_RESPONSE,
			DISCARDING,
			CLOSED
		};

		static const int	REQUEST_TIMEOUT = 60;
		static const int	SCRIPT_TIMEOUT = 30;
		static const int	SEND_TIMEOUT = 60;
		static const int	DISCARD_TIMEOUT = 5;

		State					_state;
		time_t					_deadline;
		int						_fd;
		int						_port;
		const HttpConfig		&_config;
		EventLoop				&_loop;
		const ServerConfig		*_server;	// both are known after the headers
		const LocationConfig	*_location;
		RequestParser			_parser;
		CgiProcess				*_script;
		std::string				_response;
		size_t					_sent;

		Connection(const Connection &rightSide);
		Connection	&operator=(const Connection &rightSide);

		void	setState(State state, int timeout);
		void	readRequest(void);
		void	chooseLocation(void);
		void	answer(void);
		void	startScript(const std::string &path, const std::map<std::string, std::string> &environment);
		void	onScriptEvent(int fd);
		void	finishScript(void);
		void	respond(const HttpResponse &response);
		void	respondError(int status);
		void	sendResponse(void);
		void	discardInput(void);

	public:
		Connection(int fd, int port, const HttpConfig &config, EventLoop &loop);
		~Connection();

		void	onEvent(int fd);
		void	checkTimeout(time_t now);
		bool	isClosed(void) const;
};

#endif
