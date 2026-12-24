#include "server/EventLoop.hpp"
#include <stdexcept>
#include <sys/epoll.h>
#include <unistd.h>

EventLoop::EventLoop(): _epollFd(epoll_create1(EPOLL_CLOEXEC)) {
	if (this->_epollFd == -1)
		throw std::runtime_error("epoll_create1 failed");
}

EventLoop::~EventLoop() {
	close(this->_epollFd);
}

void	EventLoop::watch(int fd, Interest interest, EventHandler *handler) {
	const uint32_t	masks[] = {0, EPOLLIN, EPOLLOUT};
	const int		operation = this->_handlers.count(fd) == 0 ? EPOLL_CTL_ADD : EPOLL_CTL_MOD;
	epoll_event		event = epoll_event();

	event.events = masks[interest];
	event.data.fd = fd;
	if (epoll_ctl(this->_epollFd, operation, fd, &event) == -1)
		throw std::runtime_error("epoll_ctl failed");
	this->_handlers[fd] = handler;
}

void	EventLoop::unwatch(int fd) {
	if (this->_handlers.erase(fd) == 1)
		epoll_ctl(this->_epollFd, EPOLL_CTL_DEL, fd, NULL);
}

/*
	A handler can unwatch the descriptor of a later event, so each one is looked
	up again.
*/
void	EventLoop::wait(int milliseconds) {
	epoll_event	events[MAX_EVENTS];
	const int	count = epoll_wait(this->_epollFd, events, MAX_EVENTS, milliseconds);

	for (int i = 0; i < count; i++) {
		const int										fd = events[i].data.fd;
		const std::map<int, EventHandler *>::iterator	handler = this->_handlers.find(fd);

		if (handler != this->_handlers.end())
			handler->second->onEvent(fd);
	}
}
