#pragma once

using stdx::collections::Vector;
using stdx::fs::Path;
using stdx::ranges::RangeValue;
using stdx::thread::Thread;

using namespace stdx::os;

/**
 * @namespace stdx::process
 * @brief Standard library process managing operations.
 */
namespace stdx::process {
    #ifdef _WIN32
    /**
     * @brief A process-wide job object configured to kill its members when its
     * last handle closes.
     *
     * The handle is created once and held for the lifetime of this process (the
     * OS closes it on exit or TerminateProcess), so any child assigned to the job
     * is terminated when the parent dies - which a destructor cannot guarantee.
     * Returns nullptr if the job could not be created or configured.
     */
    [[nodiscard]]
    inline win32::Handle parent_death_job() noexcept {
        static win32::Handle job = [] noexcept -> win32::Handle {
            win32::Handle handle = win32::CreateJobObjectW(nullptr, nullptr);
            if (handle == nullptr) {
                return nullptr;
            }
            // Qualified: winnt.h also has a global enumerator of this exact name
            // (JOBOBJECTINFOCLASS::JobObjectExtendedLimitInformation), so the bare
            // spelling is either ambiguous with it or resolves to a value.
            win32::JobObjectExtendedLimitInformation info{};
            info.BasicLimitInformation.LimitFlags = win32::JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE_FLAG;
            if (!win32::SetInformationJobObject(
                handle, win32::JobObjectExtendedLimitInfoClass, &info, sizeof(info)
            )) {
                win32::CloseHandle(handle);
                return nullptr;
            }
            return handle;
        }();
        return job;
    }
    #endif
}


/**
 * @namespace stdx::process
 * @brief Standard library process managing operations.
 */
export namespace stdx::process {
    /**
     * @class Builder
     * @brief Builder for configuring and spawning a child process.
     *
     * @code
     *   Expected<Output, ErrorCode> result = Process::Builder("ls")
     *       .arg("-la")
     *       .current_dir("/tmp")
     *       .stdout(Stdio::PIPED)
     *       .output();
     * @endcode
     */
    class [[nodiscard]] Process::Builder {
    private:
        Vector<String> _prog_args; /// The program and its arguments (first element is the program).
        Vector<Pair<String, String>> _env_set; ///< Environment variables to set (key-value pairs).
        Vector<String> _env_rem; ///< Environment variable keys to remove.
        String _prog; ///< The program to execute.
        Optional<Path> _cwd; ///< Optional working directory for the child process.
        Stdio _stdin_cfg = Stdio::INHERIT; ///< Configuration for the child's standard input stream.
        Stdio _stdout_cfg = Stdio::INHERIT; ///< Configuration for the child's standard output stream.
        Stdio _stderr_cfg = Stdio::INHERIT; ///< Configuration for the child's standard error stream.
        bool _env_clr = false; ///< If true, start with an empty environment instead of inheriting the parent's.
        bool _kill_with_parent = false; ///< If true, ask the OS to kill the child when this process dies (Linux: PR_SET_PDEATHSIG).

        #if defined(__unix__) || defined(__APPLE__)
        [[nodiscard]]
        Expected<Process, ErrorCode> spawn_unix() const {
            i32 in_r = -1;
            i32 in_w = -1;
            i32 out_r = -1;
            i32 out_w = -1;
            i32 err_r = -1;
            i32 err_w = -1;
            // One descriptor on /dev/null, shared by however many of the three
            // streams asked for NULL_DEV, and opened only if any of them did.
            i32 null_dev = -1;

            auto cleanup = [&] noexcept -> void {
                for (i32 fd : {in_r, in_w, out_r, out_w, err_r, err_w, null_dev}) {
                    if (fd != -1) {
                        unix::close(fd);
                    }
                }
            };
            auto make_pipe = [](i32& r, i32& w) noexcept -> bool {
                i32 fds[2];
                if (unix::pipe(fds) == -1) {
                    return false;
                }
                r = fds[0];
                w = fds[1];
                return true;
            };

            if (_stdin_cfg == Stdio::PIPED && !make_pipe(in_r,  in_w)) {
                cleanup();
                return Unexpected(ErrorCode(unix::errnov(), Ops::system_category()));
            }
            if (_stdout_cfg == Stdio::PIPED && !make_pipe(out_r, out_w)) {
                cleanup();
                return Unexpected(ErrorCode(unix::errnov(), Ops::system_category()));
            }
            if (_stderr_cfg == Stdio::PIPED && !make_pipe(err_r, err_w)) {
                cleanup();
                return Unexpected(ErrorCode(unix::errnov(), Ops::system_category()));
            }

            if (_stdin_cfg == Stdio::NULL_DEV || _stdout_cfg == Stdio::NULL_DEV || _stderr_cfg == Stdio::NULL_DEV) {
                null_dev = static_cast<i32>(unix::open("/dev/null", unix::O_RDWR));
                if (null_dev == -1) {
                    cleanup();
                    return Unexpected(ErrorCode(unix::errnov(), Ops::system_category()));
                }
            }

            #ifdef __linux__
            const i32 parent_pid = unix::getpid();
            #endif

            i32 raw_pid = static_cast<i32>(unix::fork());
            if (raw_pid == -1) {
                i32 e = unix::errnov();
                cleanup();
                return Unexpected(ErrorCode(e, Ops::system_category()));
            }

            if (raw_pid == 0) {
                #ifdef __linux__
                if (_kill_with_parent) {
                    linux::sys::prctl(
                        linux::sys::PR_SET_PDEATHSIG_OPTION,
                        static_cast<unsigned long>(Signal::KILL)
                    );
                    if (unix::getppid() != parent_pid) {
                        unix::_exit(127);
                    }
                }
                #endif

                auto dup_or_die = [](i32 src, i32 dst) noexcept -> void {
                    if (src != -1 && unix::dup2(src, dst) == -1) {
                        unix::_exit(127);
                    }
                };

                switch (_stdin_cfg) {
                    case Stdio::PIPED:
                        dup_or_die(in_r, unix::STDIN_FILENO);
                        break;
                    case Stdio::NULL_DEV:
                        dup_or_die(null_dev, unix::STDIN_FILENO);
                        break;
                    case Stdio::INHERIT:
                        break;
                }
                switch (_stdout_cfg) {
                    case Stdio::PIPED:
                        dup_or_die(out_w, unix::STDOUT_FILENO);
                        break;
                    case Stdio::NULL_DEV:
                        dup_or_die(null_dev,  unix::STDOUT_FILENO);
                        break;
                    case Stdio::INHERIT:
                        break;
                }
                switch (_stderr_cfg) {
                    case Stdio::PIPED:
                        dup_or_die(err_w, unix::STDERR_FILENO);
                        break;
                    case Stdio::NULL_DEV:
                        dup_or_die(null_dev, unix::STDERR_FILENO);
                        break;
                    case Stdio::INHERIT:
                        break;
                }
                for (i32 fd : {in_r, in_w, out_r, out_w, err_r, err_w, null_dev}) {
                    if (fd != -1) {
                        unix::close(fd);
                    }
                }

                if (_cwd.has_value() && unix::chdir(_cwd->c_str()) == -1) {
                    unix::_exit(127);
                }

                if (_env_clr) {
                    #ifdef __APPLE__
                    // Darwin has no clearenv(); emptying environ has the same
                    // effect on the upcoming execvp.
                    static char* empty_env[] = {nullptr};
                    unix::environ = empty_env;
                    #else
                    unix::clearenv();
                    #endif
                }
                for (const String& key : _env_rem) {
                    unix::unsetenv(key.c_str());
                }
                for (auto& [key, val] : _env_set) {
                    unix::setenv(key.c_str(), val.c_str(), 1);
                }

                Vector<const char*> argv;
                argv.reserve(_prog_args.size() + 2);
                argv.push_back(_prog.c_str());
                for (const String& a : _prog_args) {
                    argv.push_back(a.c_str());
                }
                argv.push_back(nullptr);

                unix::execvp(_prog.c_str(), const_cast<char* const*>(argv.data()));
                unix::_exit(127);
            }

            for (i32 fd : {in_r, out_w, err_w, null_dev}) {
                if (fd != -1) {
                    unix::close(fd);
                }
            }

            Process child(raw_pid, in_w, out_r, err_r);
            return child;
        }
        #endif

        #ifdef _WIN32
        [[nodiscard]]
        Expected<Process, ErrorCode> spawn_win32() const {
            win32::SecurityAttributes sa(sizeof(sa), nullptr, true);
            win32::Handle in_r = win32::INVALID_HANDLE_VALUE;
            win32::Handle in_w = win32::INVALID_HANDLE_VALUE;
            win32::Handle out_r = win32::INVALID_HANDLE_VALUE;
            win32::Handle out_w = win32::INVALID_HANDLE_VALUE;
            win32::Handle err_r = win32::INVALID_HANDLE_VALUE;
            win32::Handle err_w = win32::INVALID_HANDLE_VALUE;
            // One handle on NUL, shared by however many of the three streams
            // asked for NULL_DEV, and opened only if any of them did.
            win32::Handle null_dev = win32::INVALID_HANDLE_VALUE;

            auto close_h = [](win32::Handle& h) noexcept -> void {
                if (h != win32::INVALID_HANDLE_VALUE) {
                    win32::CloseHandle(h); h = win32::INVALID_HANDLE_VALUE;
                }
            };
            auto cleanup = [&] noexcept -> void {
                for (win32::Handle* h : {&in_r, &in_w, &out_r, &out_w, &err_r, &err_w, &null_dev}) {
                    close_h(*h);
                }
            };
            auto make_pipe = [&](win32::Handle& r, win32::Handle& w, bool parent_is_r) -> bool {
                if (!win32::CreatePipe(&r, &w, &sa, 0)) {
                    return false;
                }
                win32::SetHandleInformation(parent_is_r ? r : w, win32::HANDLE_FLAG_INHERIT, 0);
                return true;
            };

            if (_stdin_cfg == Stdio::PIPED && !make_pipe(in_r, in_w, false)) {
                cleanup();
                return Unexpected(ErrorCode(static_cast<i32>(win32::GetLastError()), Ops::system_category()));
            }
            if (_stdout_cfg == Stdio::PIPED && !make_pipe(out_r, out_w, true)) {
                cleanup();
                return Unexpected(ErrorCode(static_cast<i32>(win32::GetLastError()), Ops::system_category()));
            }
            if (_stderr_cfg == Stdio::PIPED && !make_pipe(err_r, err_w, true)) {
                cleanup();
                return Unexpected(ErrorCode(static_cast<i32>(win32::GetLastError()), Ops::system_category()));
            }

            if (_stdin_cfg == Stdio::NULL_DEV || _stdout_cfg == Stdio::NULL_DEV || _stderr_cfg == Stdio::NULL_DEV) {
                null_dev = win32::CreateFileW(
                    L"NUL",
                    win32::GENERIC_READ | win32::GENERIC_WRITE,
                    win32::FILE_SHARE_READ | win32::FILE_SHARE_WRITE,
                    &sa,
                    win32::OPEN_EXISTING,
                    0,
                    nullptr
                );
                if (null_dev == win32::INVALID_HANDLE_VALUE) {
                    cleanup();
                    return Unexpected(ErrorCode(static_cast<i32>(win32::GetLastError()), Ops::system_category()));
                }
            }

            win32::StartupInfoW si {
                .cb = static_cast<win32::DWord>(sizeof(win32::StartupInfoW)),
                .dwFlags = win32::STARTF_USESTDHANDLES,
                .hStdInput = (_stdin_cfg == Stdio::PIPED)
                    ? in_r : (_stdin_cfg == Stdio::NULL_DEV)
                    ? null_dev : win32::GetStdHandle(win32::STD_INPUT_HANDLE),
                .hStdOutput = (_stdout_cfg == Stdio::PIPED)
                    ? out_w : (_stdout_cfg == Stdio::NULL_DEV)
                    ? null_dev : win32::GetStdHandle(win32::STD_OUTPUT_HANDLE),
                .hStdError = (_stderr_cfg == Stdio::PIPED)
                    ? err_w : (_stderr_cfg == Stdio::NULL_DEV)
                    ? null_dev : win32::GetStdHandle(win32::STD_ERROR_HANDLE)
            };

            WideString cmdline;
            cmdline += L'"';
            cmdline.append(_prog.begin(), _prog.end());
            cmdline += L'"';
            for (const String& a : _prog_args) {
                cmdline += L" \"";
                cmdline.append(a.begin(), a.end());
                cmdline += L'"';
            }

            WideString wcwd;
            if (_cwd.has_value()) {
                wcwd = _cwd->wstring();
            }

            win32::ProcessInformation pi;
            // When linking the child to our lifetime, start it suspended so it can
            // be placed in the kill-on-close job before it (or any of its own
            // children) runs - closing the create/assign race.
            const unsigned long flags = _kill_with_parent ? win32::CREATE_SUSPENDED_FLAG : 0ul;
            if (!win32::CreateProcessW(
                nullptr,
                cmdline.data(),
                nullptr,
                nullptr,
                true,
                flags,
                nullptr,
                _cwd ? wcwd.c_str() : nullptr,
                &si,
                &pi
            )) {
                cleanup();
                return Unexpected(ErrorCode(static_cast<i32>(win32::GetLastError()), Ops::system_category()));
            }

            if (_kill_with_parent) {
                if (win32::Handle job = parent_death_job(); job != nullptr) {
                    win32::AssignProcessToJobObject(job, pi.hProcess);
                }
                win32::ResumeThread(pi.hThread);
            }

            for (win32::Handle* h : {&in_r, &out_w, &err_w, &null_dev}) {
                close_h(*h);
            }

            Process child(pi.hProcess, pi.hThread, in_w, out_r, err_r);
            return child;
        }
        #endif
    public:
        /**
         * @brief Construct a Builder for the given program name (searched via PATH).
         * @param program The name of the program to execute.
         */
        explicit Builder(StringView program):
            _prog{program} {}

        Builder& arg(StringView a) {
            _prog_args.emplace_back(a);
            return *this;
        }

        Builder& env(StringView k, StringView v) {
            _env_set.emplace_back(k, v);
            return *this;
        }

        Builder& env_remove(StringView k) {
            _env_rem.emplace_back(k);
            return *this;
        }

        Builder& env_clear() noexcept {
            _env_clr = true;
            return *this;
        }

        /**
         * @brief Ask the OS to kill the spawned child if this (parent) process
         * dies - including on SIGKILL or a crash, which a Process destructor cannot
         * cover because it never runs in those cases.
         *
         * Linux: sets PR_SET_PDEATHSIG(SIGKILL) on the child, with a getppid()
         * race guard for a parent that exits during the fork. Note the "parent"
         * is the spawning thread, and the setting is cleared by a set-user-ID/
         * set-group-ID execve.
         *
         * Windows: assigns the child to a process-wide job object created with
         * JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; the kernel kills the job's processes
         * when this process exits or is terminated.
         *
         * Other platforms (e.g. macOS/BSD): no effect - no equivalent primitive.
         */
        Builder& terminate_on_parent_exit() noexcept {
            _kill_with_parent = true;
            return *this;
        }

        Builder& current_dir(const Path& path) noexcept {
            _cwd = path;
            return *this;
        }

        Builder& stdin(Stdio s) noexcept {
            _stdin_cfg = s;
            return *this;
        }

        Builder& stdout(Stdio s) noexcept {
            _stdout_cfg = s;
            return *this;
        }

        Builder& stderr(Stdio s) noexcept {
            _stderr_cfg = s;
            return *this;
        }

        /**
         * @brief Append all arguments from any input range of string-like values.
         * @tparam R The type of the input range.
         * @param range The input range of string-like values.
         * @return Builder& A reference to the modified Builder object.
         */
        template <InputRange R>
            requires ConvertibleTo<RangeValue<R>, StringView>
        Builder& args(R&& range) {
            for (ConvertibleTo<StringView> auto&& a : range) {
                _prog_args.emplace_back(StringView(a));
            }
            return *this;
        }

        /**
         * @brief Build a Builder from a single argv-style range: the first element
         * is the program (searched via PATH) and the remaining elements are its
         * arguments.
         * @tparam R The type of the input range.
         * @param args The input range of string-like values (program first).
         * @return Builder A Builder configured with the given program and arguments.
         */
        template <InputRange R>
            requires ConvertibleTo<RangeValue<R>, StringView>
        [[nodiscard]]
        static Builder from_args(R&& range) {
            Builder b{""sv};
            bool first = true;
            for (ConvertibleTo<StringView> auto&& a : range) {
                if (first) {
                    b._prog = String(StringView(a));
                    first = false;
                } else {
                    b._prog_args.emplace_back(a);
                }
            }
            return b;
        }

        /**
         * @brief Build from an argv-style range and spawn immediately, with stdio
         * inherited from the parent.
         * @tparam R The type of the input range.
         * @param args The input range of string-like values (program first).
         * @return Expected<Process, ErrorCode> A handle to the spawned child or an error.
         */
        template <InputRange R>
            requires ConvertibleTo<RangeValue<R>, StringView>
        [[nodiscard]]
        static Expected<Process, ErrorCode> spawn_from_args(R&& args) {
            return from_args(static_cast<R&&>(args)).spawn();
        }

        [[nodiscard]]
        StringView program() const noexcept {
            return _prog;
        }

        [[nodiscard]]
        const Vector<String>& args() const noexcept {
            return _prog_args;
        }

        /**
         * @brief Spawn the child, returning a handle. Stdio streams follow their configured Stdio mode.
         * @return Expected<Process, ErrorCode> A handle to the spawned child process or an error.
         */
        [[nodiscard]]
        Expected<Process, ErrorCode> spawn() const {
            if (_prog.empty()) {
                return Unexpected(Ops::error_code(Errc::INVALID_ARGUMENT));
            }
            #if defined(__unix__) || defined(__APPLE__)
            return spawn_unix();
            #elifdef _WIN32
            return spawn_win32();
            #else
            return Unexpected(make_error_code(Errc::FUNCTION_NOT_SUPPORTED));
            #endif
        }

        /**
         * @brief Spawn the child, wait for it to exit, and return its ExitStatus.
         * @return Expected<ExitStatus, ErrorCode> The exit status of the spawned child process or an error.
         * Stdout/stderr are inherited from the parent.
         */
        [[nodiscard]]
        Expected<ExitStatus, ErrorCode> status() const {
            Expected<Process, ErrorCode> child = spawn();
            if (!child.has_value()) {
                return Unexpected(child.error());
            }
            return child->wait();
        }

        /**
         * @brief Spawn the child with stdout/stderr piped and stdin on the null
         * device, wait for exit, and return the captured Output.
         * @return Expected<Output, ErrorCode> The captured output of the spawned child process or an error.
         */
        [[nodiscard]]
        Expected<Output, ErrorCode> output() const {
            Builder temp(*this);
            temp.stdin(Stdio::NULL_DEV)
                .stdout(Stdio::PIPED)
                .stderr(Stdio::PIPED);
            Expected<Process, ErrorCode> child = temp.spawn();
            if (!child.has_value()) {
                return Unexpected(child.error());
            }
            return child->wait_with_output();
        }
    };
}
