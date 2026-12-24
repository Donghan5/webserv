#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

/*
	Settings that can be written in an http, a server or a location block.
	A block without a setting uses the one of the block around it.
*/
struct Settings {
	static const long		UNLIMITED = -1;

	std::string					root;
	bool						hasMaxBodySize;
	long					maxBodySize;
	std::vector<std::string>	index;
	std::map<int, std::string>	errorPages;
	int							redirectStatus;
	std::string					redirectUrl;

	Settings();
	void	inheritFrom(const Settings &outer);
};

struct LocationConfig: public Settings {
	std::string				path;
	std::string				alias;
	std::string				uploadStore;
	bool					autoindex;
	std::set<std::string>	allowedMethods;

	LocationConfig();
	void	inheritFromLocation(const LocationConfig &outer);
};

struct ServerConfig: public Settings {
	std::string					host;
	int							port;
	std::vector<std::string>	names;
	std::vector<LocationConfig>	locations;

	ServerConfig();
	const LocationConfig	*findLocation(const std::string &path) const;
};

struct HttpConfig: public Settings {
	std::vector<ServerConfig>	servers;

	HttpConfig();
	const ServerConfig	&findServer(int port, const std::string &hostName) const;
};

#endif
