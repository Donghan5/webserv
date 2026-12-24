#include "server/Connection.hpp"
#include "http/HttpError.hpp"
#include "http/RequestHandler.hpp"
#include "Logger.hpp"
#include "Utils.hpp"
#include <sys/socket.h>
#include <unistd.h>

Connection::Connection(int fd, int port, const HttpConfig &config, EventLoop &loop):
	_fd(fd), _port(port), _config(config), _loop(loop),
	_server(NULL), _location(NULL), _script(NULL), _sent(0) {
	this->_loop.watch(this->_fd, EventLoop::READ, this);
	this->setState(READING_REQUEST, REQUEST_TIMEOUT);
}

Connection::~Connection() {
	if (this->_script != NULL) {
		this->_loop.unwatch(this->_script->getInputFd());
		this->_loop.unwatch(this->_script->getOutputFd());
		delete this->_script;
	}
	this->_loop.unwatch(this->_fd);
	close(this->_fd);
}

void	Connection::setState(State state, int timeout) {
	this->_state = state;
	this->_deadline = std::time(NULL) + timeout;
}

bool	Connection::isClosed(void) const {
	return this->_state == CLOSED;
}

void	Connection::onEvent(int fd) {
	if (this->_script != NULL && fd != this->_fd)
		this->onScriptEvent(fd);
	else if (this->_state == READING_REQUEST)
		this->readRequest();
	else if (this->_state == SENDING_RESPONSE)
		this->sendResponse();
	else if (this->_state == DISCARDING)
		this->discardInput();
	else
		this->_state = CLOSED;	// the client left while its script was running
}

void	Connection::checkTimeout(time_t now) {
	if (now < this->_deadline)
		return ;
	if (this->_state == READING_REQUEST)
		this->respondError(408);
	else if (this->_state == RUNNING_SCRIPT)
		this->respondError(504);
	else
		this->_state = CLOSED;
}

void	Connection::readRequest(void) {
	char			buffer[65536];
	const ssize_t	length = recv(this->_fd, buffer, sizeof(buffer), 0);

	if (length <= 0) {
		this->_state = CLOSED;
		return ;
	}
	this->_deadline = std::time(NULL) + REQUEST_TIMEOUT;
	try {
		this->_parser.add(buffer, length);
		if (this->_parser.isHeadComplete()) {
			this->chooseLocation();
			this->_parser.readBody(this->_location->maxBodySize);
		}
		if (this->_parser.isComplete())
			this->answer();
	}
	catch (const HttpError &error) {
		this->respondError(error.getStatus());
	}
	catch (const std::exception &error) {
		Logger::log(Logger::ERROR, error.what());
		this->respondError(500);
	}
}

void	Connection::chooseLocation(void) {
	const HttpRequest	&request = this->_parser.getRequest();

	this->_server = &this->_config.findServer(this->_port, request.getHostName());
	this->_location = this->_server->findLocation(request.path);
	if (this->_location == NULL)
		throw HttpError(404);
}

void	Connection::answer(void) {
	const RequestHandler	handler(this->_parser.getRequest(), *this->_location);

	if (handler.isRedirected())
		this->respond(handler.redirect());
	else if (!handler.isMethodAllowed())
		throw HttpError(405);
	else if (handler.isScript())
		this->startScript(handler.getFilePath(), handler.getScriptEnvironment(this->_port));
	else
		this->respond(handler.handle());
}

void	Connection::startScript(const std::string &path,
	const std::map<std::string, std::string> &environment) {
	this->_script = new CgiProcess(path, environment, this->_parser.getRequest().body);
	this->_loop.watch(this->_fd, EventLoop::NOTHING, this);
	this->_loop.watch(this->_script->getInputFd(), EventLoop::WRITE, this);
	this->_loop.watch(this->_script->getOutputFd(), EventLoop::READ, this);
	this->setState(RUNNING_SCRIPT, SCRIPT_TIMEOUT);
}

void	Connection::onScriptEvent(int fd) {
	if (fd == this->_script->getInputFd()) {
		if (!this->_script->writeInput()) {
			this->_loop.unwatch(fd);
			this->_script->closeInput();
		}
	}
	else if (!this->_script->readOutput())
		this->finishScript();
}

void	Connection::finishScript(void) {
	try {
		this->respond(HttpResponse::fromCgiOutput(this->_script->getOutput()));
	}
	catch (const HttpError &error) {
		this->respondError(error.getStatus());
	}
}

void	Connection::respond(const HttpResponse &response) {
	const HttpRequest	&request = this->_parser.getRequest();

	Logger::log(response.getStatus() < 500 ? Logger::INFO : Logger::ERROR,
		request.method + " " + request.path + " " + Utils::toString(response.getStatus()));
	if (this->_script != NULL) {
		this->_loop.unwatch(this->_script->getInputFd());
		this->_loop.unwatch(this->_script->getOutputFd());
	}
	this->_response = response.toString();
	this->_loop.watch(this->_fd, EventLoop::WRITE, this);
	this->setState(SENDING_RESPONSE, SEND_TIMEOUT);
}

/*
	Before the location is known, only the error pages of the http block apply.
*/
void	Connection::respondError(int status) {
	const Settings	*settings = &this->_config;

	if (this->_location != NULL)
		settings = this->_location;
	else if (this->_server != NULL)
		settings = this->_server;

	HttpResponse	response = RequestHandler::makeError(status, *settings);

	if (status == 405) {
		std::string	methods;

		for (std::set<std::string>::const_iterator it = this->_location->allowedMethods.begin();
			it != this->_location->allowedMethods.end(); ++it)
			methods += (methods.empty() ? "" : ", ") + *it;
		response.addHeader("Allow", methods);
	}
	this->respond(response);
}

void	Connection::sendResponse(void) {
	const ssize_t	length = send(this->_fd, this->_response.data() + this->_sent,
		this->_response.length() - this->_sent, 0);

	if (length <= 0) {
		this->_state = CLOSED;
		return ;
	}
	this->_sent += length;
	this->_deadline = std::time(NULL) + SEND_TIMEOUT;
	if (this->_sent < this->_response.length())
		return ;
	if (this->_parser.isComplete())
		this->_state = CLOSED;
	else {
		this->_loop.watch(this->_fd, EventLoop::READ, this);
		this->setState(DISCARDING, DISCARD_TIMEOUT);
	}
}

void	Connection::discardInput(void) {
	char	buffer[65536];

	if (recv(this->_fd, buffer, sizeof(buffer), 0) <= 0)
		this->_state = CLOSED;
}
