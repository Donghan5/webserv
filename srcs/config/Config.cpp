#include "config/Config.hpp"
#include <algorithm>

Settings::Settings(): hasMaxBodySize(false), maxBodySize(UNLIMITED), redirectStatus(0) {}

void	Settings::inheritFrom(const Settings &outer) {
	if (this->root.empty())
		this->root = outer.root;
	if (!this->hasMaxBodySize) {
		this->hasMaxBodySize = outer.hasMaxBodySize;
		this->maxBodySize = outer.maxBodySize;
	}
	if (this->index.empty())
		this->index = outer.index;
	if (this->redirectUrl.empty()) {
		this->redirectStatus = outer.redirectStatus;
		this->redirectUrl = outer.redirectUrl;
	}
	// insert keeps the pages that are already set
	this->errorPages.insert(outer.errorPages.begin(), outer.errorPages.end());
}

LocationConfig::LocationConfig(): autoindex(false) {}

void	LocationConfig::inheritFromLocation(const LocationConfig &outer) {
	this->inheritFrom(outer);
	if (this->allowedMethods.empty())
		this->allowedMethods = outer.allowedMethods;
}

ServerConfig::ServerConfig(): host("0.0.0.0"), port(0) {}

/*
	True for the location /images with the paths /images and /images/cat.png,
	but not with /images-old.
*/
static bool	isInside(const std::string &path, std::string location) {
	if (!location.empty() && location[location.length() - 1] == '/')
		location.erase(location.length() - 1);
	return path.compare(0, location.length(), location) == 0
		&& (path.length() == location.length() || path[location.length()] == '/');
}

/*
	The longest matching location wins. Returns NULL when there is none.
*/
const LocationConfig	*ServerConfig::findLocation(const std::string &path) const {
	const LocationConfig	*best = NULL;

	for (size_t i = 0; i < this->locations.size(); i++) {
		const LocationConfig	&location = this->locations[i];

		if (isInside(path, location.path)
			&& (best == NULL || location.path.length() > best->path.length()))
			best = &location;
	}
	return best;
}

HttpConfig::HttpConfig() {
	const int	statuses[] = {400, 401, 402, 403, 404, 405, 406, 407, 408, 500, 502, 503, 504};

	this->root = "./www";
	this->hasMaxBodySize = true;
	this->maxBodySize = 1000 * 1000;
	for (size_t i = 0; i < sizeof(statuses) / sizeof(*statuses); i++) {
		const std::string	name(1, '0' + statuses[i] / 100);

		this->errorPages[statuses[i]] = "default_errors/" + name
			+ static_cast<char>('0' + statuses[i] / 10 % 10)
			+ static_cast<char>('0' + statuses[i] % 10) + ".html";
	}
}

/*
	The first server of a port answers the requests for unknown host names.
*/
const ServerConfig	&HttpConfig::findServer(int port, const std::string &hostName) const {
	const ServerConfig	*fallback = NULL;

	for (size_t i = 0; i < this->servers.size(); i++) {
		const ServerConfig	&server = this->servers[i];

		if (server.port != port)
			continue ;
		if (std::find(server.names.begin(), server.names.end(), hostName) != server.names.end())
			return server;
		if (fallback == NULL)
			fallback = &server;
	}
	return *fallback;
}
