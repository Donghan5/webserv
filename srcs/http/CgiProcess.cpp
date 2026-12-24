#include "http/CgiProcess.hpp"
#include "http/HttpError.hpp"
#include "Utils.hpp"
#include <csignal>
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

std::string	CgiProcess::findInterpreter(const std::string &path) {
	if (Utils::endsWith(path, ".py"))
		return "/usr/bin/python3";
	if (Utils::endsWith(path, ".php"))
		return "/usr/bin/php";
	if (Utils::endsWith(path, ".pl"))
		return "/usr/bin/perl";
	if (Utils::endsWith(path, ".sh"))
		return "/bin/bash";
	return "";
}

static void	closePipe(int fds[2]) {
	close(fds[0]);
	close(fds[1]);
}

CgiProcess::CgiProcess(const std::string &scriptPath,
	const std::map<std::string, std::string> &environment, const std::string &input):
	_pid(-1), _inputFd(-1), _outputFd(-1), _input(input), _written(0) {
	const std::string	interpreter = findInterpreter(scriptPath);
	int					inputPipe[2];
	int					outputPipe[2];

	if (access(scriptPath.c_str(), F_OK) != 0)
		throw HttpError(404);
	if (access(scriptPath.c_str(), R_OK) != 0)
		throw HttpError(403);
	if (access(interpreter.c_str(), X_OK) != 0 || pipe(inputPipe) == -1)
		throw HttpError(500);
	if (pipe(outputPipe) == -1) {
		closePipe(inputPipe);
		throw HttpError(500);
	}
	this->_pid = fork();
	if (this->_pid == -1) {
		closePipe(inputPipe);
		closePipe(outputPipe);
		throw HttpError(500);
	}
	if (this->_pid == 0) {
		dup2(inputPipe[0], STDIN_FILENO);
		dup2(outputPipe[1], STDOUT_FILENO);
		closePipe(inputPipe);
		closePipe(outputPipe);
		run(interpreter, scriptPath, environment);
	}
	close(inputPipe[0]);
	close(outputPipe[1]);
	this->_inputFd = inputPipe[1];
	this->_outputFd = outputPipe[0];
	Utils::setNonBlocking(this->_inputFd);
	Utils::setNonBlocking(this->_outputFd);
}

/*
	Only called in the child process, never returns. The script runs in its own
	directory, so that it can open files next to it.
*/
void	CgiProcess::run(const std::string &interpreter, const std::string &scriptPath,
	const std::map<std::string, std::string> &environment) {
	const size_t				slash = scriptPath.rfind('/');
	std::string					name = scriptPath.substr(slash + 1);
	std::vector<std::string>	variables;
	std::vector<char *>			envp;
	char						*argv[] = {
		const_cast<char *>(interpreter.c_str()), const_cast<char *>(name.c_str()), NULL
	};

	for (std::map<std::string, std::string>::const_iterator it = environment.begin();
		it != environment.end(); ++it)
		variables.push_back(it->first + "=" + it->second);
	for (size_t i = 0; i < variables.size(); i++)
		envp.push_back(const_cast<char *>(variables[i].c_str()));
	envp.push_back(NULL);
	std::signal(SIGPIPE, SIG_DFL);
	if (slash == std::string::npos || chdir(scriptPath.substr(0, slash + 1).c_str()) == 0)
		execve(argv[0], argv, &envp[0]);
	_exit(EXIT_FAILURE);
}

/*
	The script is finished here, or it is not needed anymore. waitpid does not
	block, because SIGKILL cannot be ignored.
*/
CgiProcess::~CgiProcess() {
	this->closeInput();
	close(this->_outputFd);
	kill(this->_pid, SIGKILL);
	waitpid(this->_pid, NULL, 0);
}

int	CgiProcess::getInputFd(void) const {
	return this->_inputFd;
}

int	CgiProcess::getOutputFd(void) const {
	return this->_outputFd;
}

const std::string	&CgiProcess::getOutput(void) const {
	return this->_output;
}

/*
	A script does not have to read its input, so a failed write is no error.
*/
bool	CgiProcess::writeInput(void) {
	const ssize_t	written = write(this->_inputFd,
		this->_input.data() + this->_written, this->_input.length() - this->_written);

	if (written <= 0)
		return false;
	this->_written += written;
	return this->_written < this->_input.length();
}

bool	CgiProcess::readOutput(void) {
	char			buffer[65536];
	const ssize_t	length = read(this->_outputFd, buffer, sizeof(buffer));

	if (length <= 0)
		return false;
	this->_output.append(buffer, length);
	return true;
}

/*
	The script sees the end of its input when the pipe is closed.
*/
void	CgiProcess::closeInput(void) {
	if (this->_inputFd != -1)
		close(this->_inputFd);
	this->_inputFd = -1;
}
