#include "Logger.hpp"
#include <ctime>
#include <iostream>

/*
	Errors go to the standard error output, everything else to the standard output.
*/
void	Logger::log(Level level, const std::string &message) {
	const char		*names[] = {
		"\033[34mINFO\033[0m", "\033[33mWARNING\033[0m", "\033[31mERROR\033[0m"
	};
	std::ostream	&out = level == ERROR ? std::cerr : std::cout;
	const time_t	now = std::time(NULL);
	char			date[32];

	std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
	out << "[" << date << "] [" << names[level] << "] " << message << std::endl;
}
