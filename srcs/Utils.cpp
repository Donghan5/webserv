#include "Utils.hpp"
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <fcntl.h>
#include <stdexcept>

std::string	Utils::toLower(std::string text) {
	for (size_t i = 0; i < text.length(); i++) {
		if (text[i] >= 'A' && text[i] <= 'Z')
			text[i] += 'a' - 'A';
	}
	return text;
}

std::string	Utils::trim(const std::string &text) {
	const char		*spaces = " \t\r\n";
	const size_t	first = text.find_first_not_of(spaces);

	if (first == std::string::npos)
		return "";
	return text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

bool	Utils::endsWith(const std::string &text, const std::string &ending) {
	return text.length() >= ending.length()
		&& text.compare(text.length() - ending.length(), ending.length(), ending) == 0;
}

long	Utils::parseUnsigned(const std::string &text, int base) {
	const std::string	digits = base == 16 ? "0123456789abcdefABCDEF" : "0123456789";

	if (text.empty() || text.find_first_not_of(digits) != std::string::npos)
		return -1;
	errno = 0;
	const unsigned long	number = std::strtoul(text.c_str(), NULL, base);
	if (errno == ERANGE || number > LONG_MAX)
		return -1;
	return number;
}

std::string	Utils::joinPath(const std::string &left, const std::string &right) {
	if (left.empty() || right.empty())
		return left + right;
	const bool	leftHasSlash = left[left.length() - 1] == '/';
	const bool	rightHasSlash = right[0] == '/';

	if (leftHasSlash && rightHasSlash)
		return left + right.substr(1);
	if (!leftHasSlash && !rightHasSlash)
		return left + "/" + right;
	return left + right;
}

/*
	FD_CLOEXEC keeps the sockets and pipes of the server out of the CGI scripts.
*/
void	Utils::setNonBlocking(int fd) {
	if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1 || fcntl(fd, F_SETFD, FD_CLOEXEC) == -1)
		throw std::runtime_error("fcntl failed");
}
