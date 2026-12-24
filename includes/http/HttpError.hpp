#ifndef HTTPERROR_HPP
#define HTTPERROR_HPP

#include <exception>

/*
	Thrown when a request can only be answered with an error status.
*/
class HttpError: public std::exception {
	private:
		int	_status;

	public:
		HttpError(int status): _status(status) {}

		int			getStatus(void) const { return this->_status; }
		const char	*what(void) const throw() { return "HTTP error"; }
};

#endif
