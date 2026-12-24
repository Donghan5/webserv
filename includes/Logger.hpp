#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <string>

class Logger {
	public:
		enum Level {
			INFO,
			WARNING,
			ERROR
		};

		static void	log(Level level, const std::string &message);
};

#endif
