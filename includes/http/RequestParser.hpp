#ifndef REQUESTPARSER_HPP
#define REQUESTPARSER_HPP

#include "http/HttpRequest.hpp"
#include <string>

/*
	Builds an HttpRequest from the pieces that arrive on a socket.

	HEAD --> HEAD_COMPLETE --> BODY ------------------------------> COMPLETE
	                       \-> CHUNK_SIZE <--> CHUNK_DATA, TRAILER -/

	The parser waits in HEAD_COMPLETE until readBody is called, because the
	size limit of the body depends on the path of the request.
	Invalid requests throw an HttpError.
*/
class RequestParser {
	private:
		enum State {
			HEAD,
			HEAD_COMPLETE,
			BODY,
			CHUNK_SIZE,
			CHUNK_DATA,
			TRAILER,
			COMPLETE
		};

		static const size_t	MAX_HEAD_SIZE = 16 * 1024;
		static const size_t	MAX_CHUNK_LINE = 1024;

		State		_state;
		std::string	_buffer;		// received, but not parsed yet
		HttpRequest	_request;
		long	_maxBodySize;
		size_t		_missing;		// bytes left of the body or of the chunk

		RequestParser(const RequestParser &rightSide);
		RequestParser	&operator=(const RequestParser &rightSide);

		void	parse(void);
		bool	parseNext(void);
		bool	parseHead(void);
		void	parseRequestLine(const std::string &line);
		void	parseHeader(const std::string &line);
		bool	parseBody(void);
		bool	parseChunkSize(void);
		bool	parseChunkData(void);
		bool	parseTrailer(void);
		bool	takeLine(std::string &line);
		void	checkBodySize(size_t added) const;

	public:
		RequestParser();
		~RequestParser();

		void	add(const char *data, size_t length);
		void	readBody(long maxBodySize);

		bool				isHeadComplete(void) const;
		bool				isComplete(void) const;
		const HttpRequest	&getRequest(void) const;
};

#endif
