#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include "config/Config.hpp"
#include <string>
#include <vector>

/*
	Reads an Nginx-style configuration file:

	http {
		server {
			listen 8080;
			location / {
				index index.html;
			}
		}
	}

	The file is first cut into tokens: words and the characters { } ;
	Then there is one function per kind of block. Each of them reads directives
	until the closing brace. Every mistake throws a std::runtime_error.
*/
class ConfigParser {
	private:
		typedef std::vector<std::string>	Words;

		struct Token {
			std::string	text;
			int			line;
		};

		std::vector<Token>	_tokens;
		size_t				_position;

		ConfigParser(const ConfigParser &rightSide);
		ConfigParser	&operator=(const ConfigParser &rightSide);

		void		tokenize(const std::string &text);
		std::string	peek(void) const;
		std::string	next(void);
		void		expect(const std::string &text);
		Words		readDirective(void);
		void		fail(const std::string &message) const;

		void	parseServer(HttpConfig &http);
		void	parseLocation(std::vector<LocationConfig> &locations);
		void	setHttpDirective(HttpConfig &http, const Words &words);
		void	setServerDirective(ServerConfig &server, const Words &words);
		void	setLocationDirective(LocationConfig &location, const Words &words);
		bool	setSharedDirective(Settings &settings, const Words &words);
		void	addLocation(std::vector<LocationConfig> &locations, const LocationConfig &location);
		void	checkServers(HttpConfig &http) const;

		int			parseNumber(const std::string &text, int min, int max) const;
		long	parseSize(const std::string &text) const;

	public:
		ConfigParser(const std::string &path);
		~ConfigParser();

		HttpConfig	parse(void);
};

#endif
