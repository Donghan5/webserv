#ifndef EVENTLOOP_HPP
#define EVENTLOOP_HPP

#include <map>
#include <stdint.h>

class EventHandler {
	public:
		virtual ~EventHandler() {}
		virtual void	onEvent(int fd) = 0;
};

/*
	Waits for all sockets and pipes with one epoll instance and calls the handler
	of each one that is ready.
*/
class EventLoop {
	private:
		static const int	MAX_EVENTS = 64;

		int								_epollFd;
		std::map<int, EventHandler *>	_handlers;

		EventLoop(const EventLoop &rightSide);
		EventLoop	&operator=(const EventLoop &rightSide);

	public:
		enum Interest {
			NOTHING,	// only errors and hang-ups
			READ,
			WRITE
		};

		EventLoop();
		~EventLoop();

		// Can be called again to change the interest
		void	watch(int fd, Interest interest, EventHandler *handler);
		void	unwatch(int fd);
		void	wait(int milliseconds);
};

#endif
