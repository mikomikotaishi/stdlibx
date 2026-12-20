/**
 * @file constants.cppm
 * @module core:constants
 * @brief Module file for constants of the standard library.
 *
 * This file contains the implementation of constants in the standard library.
 */

module;

// Placeholders deletes its constructor with a reason, spelled DELETE_METHOD so
// MSVC can compile it.
#include "Macros.hpp"

#include <cfenv>
#include <clocale>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <functional>

// Define fallback values for POSIX signals if not provided by the platform
#ifndef SIGHUP
#define SIGHUP 1
#endif

#ifndef SIGINT
#define SIGINT 2
#endif

#ifndef SIGQUIT
#define SIGQUIT 3
#endif

#ifndef SIGILL
#define SIGILL 4
#endif

#ifndef SIGTRAP
#define SIGTRAP 5
#endif

#ifndef SIGABRT
#define SIGABRT 6
#endif

#ifndef SIGBUS
#define SIGBUS 7
#endif

#ifndef SIGFPE
#define SIGFPE 8
#endif

#ifndef SIGKILL
#define SIGKILL 9
#endif

#ifndef SIGUSR1
#define SIGUSR1 10
#endif

#ifndef SIGSEGV
#define SIGSEGV 11
#endif

#ifndef SIGUSR2
#define SIGUSR2 12
#endif

#ifndef SIGPIPE
#define SIGPIPE 13
#endif

#ifndef SIGALRM
#define SIGALRM 14
#endif

#ifndef SIGTERM
#define SIGTERM 15
#endif

#ifndef SIGSTKFLT
#define SIGSTKFLT 16
#endif

#ifndef SIGCHLD
#define SIGCHLD 17
#endif

#ifndef SIGCONT
#define SIGCONT 18
#endif

#ifndef SIGSTOP
#define SIGSTOP 19
#endif

#ifndef SIGTSTP
#define SIGTSTP 20
#endif

#ifndef SIGTTIN
#define SIGTTIN 21
#endif

#ifndef SIGTTOU
#define SIGTTOU 22
#endif

#ifndef SIGURG
#define SIGURG 23
#endif

#ifndef SIGXCPU
#define SIGXCPU 24
#endif

#ifndef SIGXFSZ
#define SIGXFSZ 25
#endif

#ifndef SIGVTALRM
#define SIGVTALRM 26
#endif

#ifndef SIGPROF
#define SIGPROF 27
#endif

#ifndef SIGWINCH
#define SIGWINCH 28
#endif

#ifndef SIGPOLL
#define SIGPOLL 29
#endif

#ifndef SIGPWR
#define SIGPWR 30
#endif

#ifndef SIGSYS
#define SIGSYS 31
#endif

#ifndef SIGIO
#define SIGIO SIGPOLL
#endif

#ifndef SIGIOT
#define SIGIOT SIGABRT
#endif

#ifndef SIGCLD
#define SIGCLD SIGCHLD
#endif

export module stdx:constants;

/**
 * @internal
 * @namespace _detail
 * @brief Detail namespace - not to be exported for external use
 */
namespace _detail {
    constexpr auto FeAllExcept = FE_ALL_EXCEPT;
    constexpr auto FeDivByZero = FE_DIVBYZERO;
    constexpr auto FeInexact = FE_INEXACT;
    constexpr auto FeInvalid = FE_INVALID;
    constexpr auto FeOverflow = FE_OVERFLOW;
    constexpr auto FeUnderflow = FE_UNDERFLOW;

    constexpr auto FeDownward = FE_DOWNWARD;
    constexpr auto FeToNearest = FE_TONEAREST;
    constexpr auto FeTowardZero = FE_TOWARDZERO;
    constexpr auto FeUpward = FE_UPWARD;

    const auto FeDflEnv = FE_DFL_ENV;

    constexpr auto LcAll = LC_ALL;
    constexpr auto LcCollate = LC_COLLATE;
    constexpr auto LcCType = LC_CTYPE;
    constexpr auto LcMonetary = LC_MONETARY;
    constexpr auto LcNumeric = LC_NUMERIC;
    constexpr auto LcTime = LC_TIME;

    constexpr auto HugeVal = HUGE_VAL;
    constexpr auto HugeValF = HUGE_VALF;
    constexpr auto HugeValL = HUGE_VALL;
    constexpr auto Infinity = INFINITY;
    constexpr auto NaN = NAN;
    #ifdef __APPLE__
    inline const auto MathErrHandling = math_errhandling;
    #else
    constexpr auto MathErrHandling = math_errhandling;
    #endif
    constexpr auto MathErrNo = MATH_ERRNO;
    constexpr auto MathErrExcept = MATH_ERREXCEPT;
    constexpr auto FpNormal = FP_NORMAL;
    constexpr auto FpSubnormal = FP_SUBNORMAL;
    constexpr auto FpZero = FP_ZERO;
    constexpr auto FpInfinite = FP_INFINITE;
    constexpr auto FpNaN = FP_NAN;

    constexpr auto ExitSuccess = EXIT_SUCCESS;
    constexpr auto ExitFailure = EXIT_FAILURE;
    const auto MultibyteCurrentMax = MB_CUR_MAX;
    constexpr auto RandMax = RAND_MAX;

    constexpr auto SigHup = SIGHUP;
    constexpr auto SigInt = SIGINT;
    constexpr auto SigQuit = SIGQUIT;
    constexpr auto SigIll = SIGILL;
    constexpr auto SigTrap = SIGTRAP;
    constexpr auto SigAbrt = SIGABRT;
    constexpr auto SigBus = SIGBUS;
    constexpr auto SigFpe = SIGFPE;
    constexpr auto SigKill = SIGKILL;
    constexpr auto SigUsr1 = SIGUSR1;
    constexpr auto SigSegv = SIGSEGV;
    constexpr auto SigUsr2 = SIGUSR2;
    constexpr auto SigPipe = SIGPIPE;
    constexpr auto SigAlrm = SIGALRM;
    constexpr auto SigTerm = SIGTERM;
    constexpr auto SigStkFlt = SIGSTKFLT;
    constexpr auto SigChld = SIGCHLD;
    constexpr auto SigCont = SIGCONT;
    constexpr auto SigStop = SIGSTOP;
    constexpr auto SigTstp = SIGTSTP;
    constexpr auto SigTtin = SIGTTIN;
    constexpr auto SigTtou = SIGTTOU;
    constexpr auto SigUrg = SIGURG;
    constexpr auto SigXcpu = SIGXCPU;
    constexpr auto SigXfsz = SIGXFSZ;
    constexpr auto SigVtAlrm = SIGVTALRM;
    constexpr auto SigProf = SIGPROF;
    constexpr auto SigWinCh = SIGWINCH;
    constexpr auto SigPoll = SIGPOLL;
    constexpr auto SigPwr = SIGPWR;
    constexpr auto SigSys = SIGSYS;
    constexpr auto SigIo = SIGIO;
    constexpr auto SigIot = SIGIOT;
    constexpr auto SigCld = SIGCLD;

    inline const auto SigDfl = SIG_DFL;
    inline const auto SigIgn = SIG_IGN;
    inline const auto SigErr = SIG_ERR;
}

#undef FE_ALL_EXCEPT
#undef FE_DIVBYZERO
#undef FE_INEXACT
#undef FE_INVALID
#undef FE_OVERFLOW
#undef FE_UNDERFLOW

#undef FE_DOWNWARD
#undef FE_TONEAREST
#undef FE_TOWARDZERO
#undef FE_UPWARD

#undef FE_DFL_ENV

#undef LC_ALL
#undef LC_COLLATE
#undef LC_CTYPE
#undef LC_MONETARY
#undef LC_NUMERIC
#undef LC_TIME

#undef HUGE_VAL
#undef HUGE_VALF
#undef HUGE_VALL
#undef INFINITY
#undef NAN
#undef math_errhandling
#undef MATH_ERRNO
#undef MATH_ERREXCEPT
#undef FP_NORMAL 
#undef FP_SUBNORMAL
#undef FP_ZERO 
#undef FP_INFINITE
#undef FP_NAN

#undef EXIT_SUCCESS
#undef EXIT_FAILURE
#undef MB_CUR_MAX
#undef NULL
#undef RAND_MAX

#undef SIGHUP
#undef SIGINT
#undef SIGQUIT
#undef SIGILL
#undef SIGTRAP
#undef SIGABRT
#undef SIGBUS
#undef SIGFPE
#undef SIGKILL
#undef SIGUSR1
#undef SIGSEGV
#undef SIGUSR2
#undef SIGPIPE
#undef SIGALRM
#undef SIGTERM
#undef SIGSTKFLT
#undef SIGCHLD
#undef SIGCONT
#undef SIGSTOP
#undef SIGTSTP
#undef SIGTTIN
#undef SIGTTOU
#undef SIGURG
#undef SIGXCPU
#undef SIGXFSZ
#undef SIGVTALRM
#undef SIGPROF
#undef SIGWINCH
#undef SIGPOLL
#undef SIGPWR
#undef SIGSYS
#undef SIGIO
#undef SIGIOT
#undef SIGCLD
#undef SIG_DFL
#undef SIG_IGN
#undef SIG_ERR

/**
 * @namespace stdx
 * @brief Namespace for the the standard library.
 */
export namespace stdx {
    /**
     * @namespace core
     * @brief The core objects of the standard library.
     */
    namespace core {
        constexpr auto LC_ALL = _detail::LcAll;
        constexpr auto LC_COLLATE = _detail::LcCollate;
        constexpr auto LC_CTYPE = _detail::LcCType;
        constexpr auto LC_MONETARY = _detail::LcMonetary;
        constexpr auto LC_NUMERIC = _detail::LcNumeric;
        constexpr auto LC_TIME = _detail::LcTime;

        constexpr auto EXIT_SUCCESS = _detail::ExitSuccess;
        constexpr auto EXIT_FAILURE = _detail::ExitFailure;
        const auto MB_CUR_MAX = _detail::MultibyteCurrentMax;
        constexpr const void* const NULL = (void*)0;

        constexpr auto FE_ALL_EXCEPT = _detail::FeAllExcept;
        constexpr auto FE_DIVBYZERO = _detail::FeDivByZero;
        constexpr auto FE_INEXACT = _detail::FeInexact;
        constexpr auto FE_INVALID = _detail::FeInvalid;
        constexpr auto FE_OVERFLOW = _detail::FeOverflow;
        constexpr auto FE_UNDERFLOW = _detail::FeUnderflow;

        constexpr auto FE_DOWNWARD = _detail::FeDownward;
        constexpr auto FE_TONEAREST = _detail::FeToNearest;
        constexpr auto FE_TOWARDZERO = _detail::FeTowardZero;
        constexpr auto FE_UPWARD = _detail::FeUpward;

        const auto FE_DFL_ENV = _detail::FeDflEnv;

        constexpr auto HUGE_VAL = _detail::HugeVal;
        constexpr auto HUGE_VALF = _detail::HugeValF;
        constexpr auto HUGE_VALL = _detail::HugeValL;
        constexpr auto INFINITY = _detail::Infinity;
        constexpr auto NAN = _detail::NaN;
        #ifdef __APPLE__
        inline const int MATH_ERRHANDLING = _detail::MathErrHandling;
        #else
        constexpr auto MATH_ERRHANDLING = _detail::MathErrHandling;
        #endif
        constexpr auto MATH_ERRNO = _detail::MathErrNo;
        constexpr auto MATH_ERREXCEPT = _detail::MathErrExcept;
        constexpr auto FP_NORMAL = _detail::FpNormal;
        constexpr auto FP_SUBNORMAL = _detail::FpSubnormal;
        constexpr auto FP_ZERO = _detail::FpZero;
        constexpr auto FP_INFINITE = _detail::FpInfinite;
        constexpr auto FP_NAN = _detail::FpNaN;

        constexpr auto RAND_MAX = _detail::RandMax;

        class At final {
        public:
            At() = DELETE_METHOD("At is a static class and cannot be instantiated.");

            using First = decltype(std::placeholders::_1);
            using Second = decltype(std::placeholders::_2);
            using Third = decltype(std::placeholders::_3);
            using Fourth = decltype(std::placeholders::_4);
            using Fifth = decltype(std::placeholders::_5);
            using Sixth = decltype(std::placeholders::_6);
            using Seventh = decltype(std::placeholders::_7);
            using Eighth = decltype(std::placeholders::_8);
            using Ninth = decltype(std::placeholders::_9);
            using Tenth = decltype(std::placeholders::_10);
            #if defined(_MSVC_STL_VERSION) || defined(__GLIBCXX__)
            using Eleventh = decltype(std::placeholders::_11);
            using Twelfth = decltype(std::placeholders::_12);
            using Thirteenth = decltype(std::placeholders::_13);
            using Fourteenth = decltype(std::placeholders::_14);
            using Fifteenth = decltype(std::placeholders::_15);
            using Sixteenth = decltype(std::placeholders::_16);
            using Seventeenth = decltype(std::placeholders::_17);
            using Eighteenth = decltype(std::placeholders::_18);
            using Nineteenth = decltype(std::placeholders::_19);
            using Twentieth = decltype(std::placeholders::_20);
            #if defined(__GLIBCXX__)
            using TwentyFirst = decltype(std::placeholders::_21);
            using TwentySecond = decltype(std::placeholders::_22);
            using TwentyThird = decltype(std::placeholders::_23);
            using TwentyFourth = decltype(std::placeholders::_24);
            using TwentyFifth = decltype(std::placeholders::_25);
            using TwentySixth = decltype(std::placeholders::_26);
            using TwentySeventh = decltype(std::placeholders::_27);
            using TwentyEighth = decltype(std::placeholders::_28);
            using TwentyNinth = decltype(std::placeholders::_29);
            #endif
            #endif

            static constexpr First FIRST = std::placeholders::_1;
            static constexpr Second SECOND = std::placeholders::_2;
            static constexpr Third THIRD = std::placeholders::_3;
            static constexpr Fourth FOURTH = std::placeholders::_4;
            static constexpr Fifth FIFTH = std::placeholders::_5;
            static constexpr Sixth SIXTH = std::placeholders::_6;
            static constexpr Seventh SEVENTH = std::placeholders::_7;
            static constexpr Eighth EIGHTH = std::placeholders::_8;
            static constexpr Ninth NINTH = std::placeholders::_9;
            static constexpr Tenth TENTH = std::placeholders::_10;
            #if defined(_MSVC_STL_VERSION) || defined(__GLIBCXX__)
            static constexpr Eleventh ELEVENTH = std::placeholders::_11;
            static constexpr Twelfth TWELFTH = std::placeholders::_12;
            static constexpr Thirteenth THIRTEENTH = std::placeholders::_13;
            static constexpr Fourteenth FOURTEENTH = std::placeholders::_14;
            static constexpr Fifteenth FIFTEENTH = std::placeholders::_15;
            static constexpr Sixteenth SIXTEENTH = std::placeholders::_16;
            static constexpr Seventeenth SEVENTEENTH = std::placeholders::_17;
            static constexpr Eighteenth EIGHTEENTH = std::placeholders::_18;
            static constexpr Nineteenth NINETEENTH = std::placeholders::_19;
            static constexpr Twentieth TWENTIETH = std::placeholders::_20;
            #if defined(__GLIBCXX__)
            static constexpr TwentyFirst TWENTY_FIRST = std::placeholders::_21;
            static constexpr TwentySecond TWENTY_SECOND = std::placeholders::_22;
            static constexpr TwentyThird TWENTY_THIRD = std::placeholders::_23;
            static constexpr TwentyFourth TWENTY_FOURTH = std::placeholders::_24;
            static constexpr TwentyFifth TWENTY_FIFTH = std::placeholders::_25;
            static constexpr TwentySixth TWENTY_SIXTH = std::placeholders::_26;
            static constexpr TwentySeventh TWENTY_SEVENTH = std::placeholders::_27;
            static constexpr TwentyEighth TWENTY_EIGHTH = std::placeholders::_28;
            static constexpr TwentyNinth TWENTY_NINTH = std::placeholders::_29;
            #endif
            #endif
        };
    }

    /**
     * @namespace process
     * @brief Standard library process managing operations.
     */
    namespace process {
        constexpr int SIGHUP = _detail::SigHup; ///< Hangup.
        constexpr int SIGINT = _detail::SigInt; ///< Interactive attention signal.
        constexpr int SIGQUIT = _detail::SigQuit; ///< Quit.
        constexpr int SIGILL = _detail::SigIll; ///< Illegal instruction.
        constexpr int SIGTRAP = _detail::SigTrap; ///< Trace/breakpoint trap.
        constexpr int SIGABRT = _detail::SigAbrt; ///< Abnormal termination.
        constexpr int SIGBUS = _detail::SigBus; ///< Bus error.
        constexpr int SIGFPE = _detail::SigFpe; ///< Erroneous arithmetic operation.
        constexpr int SIGKILL = _detail::SigKill; ///< Killed.
        constexpr int SIGUSR1 = _detail::SigUsr1; ///< User-defined signal 1.
        constexpr int SIGSEGV = _detail::SigSegv; ///< Invalid access to storage.
        constexpr int SIGUSR2 = _detail::SigUsr2; ///< User-defined signal 2.
        constexpr int SIGPIPE = _detail::SigPipe; ///< Broken pipe.
        constexpr int SIGALRM = _detail::SigAlrm; ///< Alarm clock.
        constexpr int SIGTERM = _detail::SigTerm; ///< Termination request.
        constexpr int SIGSTKFLT = _detail::SigStkFlt; ///< Stack fault (obsolete).
        constexpr int SIGCHLD = _detail::SigChld; ///< Process terminated or stopped.
        constexpr int SIGCONT = _detail::SigCont; ///< Continue.
        constexpr int SIGSTOP = _detail::SigStop; ///< Stop, unblockable.
        constexpr int SIGTSTP = _detail::SigTstp; ///< Keyboard stop.
        constexpr int SIGTTIN = _detail::SigTtin; ///< Background read from control terminal.
        constexpr int SIGTTOU = _detail::SigTtou; ///< Background write to control terminal.
        constexpr int SIGURG = _detail::SigUrg; ///< Urgent data is available at a socket.
        constexpr int SIGXCPU = _detail::SigXcpu; ///< CPU time limit exceeded.
        constexpr int SIGXFSZ = _detail::SigXfsz; ///< File size limit exceeded.
        constexpr int SIGVTALRM = _detail::SigVtAlrm; ///< Virtual timer expired.
        constexpr int SIGPROF = _detail::SigProf; ///< Profiling timer expired.
        constexpr int SIGWINCH = _detail::SigWinCh; ///< Window size change (4.3 BSD, Sun).
        constexpr int SIGPOLL = _detail::SigPoll; ///< Pollable event occurred (System V).
        constexpr int SIGPWR = _detail::SigPwr; ///< Power failure imminent.
        constexpr int SIGSYS = _detail::SigSys; ///< Bad system call.

        // Historical signals and archaic names for compatibility
        constexpr int SIGIO = _detail::SigIo; ///< I/O now possible (4.2 BSD).
        constexpr int SIGIOT = _detail::SigIot; ///< IOT instruction, abort() on a PDP-11.
        constexpr int SIGCLD = _detail::SigCld; ///< Old System V name for SIGCHLD.

        inline const auto SIG_DFL = _detail::SigDfl; ///< Default signal handler.
        inline const auto SIG_IGN = _detail::SigIgn; ///< Ignore signal handler.
        inline const auto SIG_ERR = _detail::SigErr; ///< Error return value.
    }
}

/**
 * @internal
 * @namespace _detail
 * @brief Detail namespace - not to be exported for external use
 */
namespace _detail {
    constexpr auto Eof = EOF;
    constexpr auto FopenMax = FOPEN_MAX;
    constexpr auto FilenameMax = FILENAME_MAX;
    constexpr auto BufSiz = BUFSIZ;
    constexpr auto Iofbf = _IOFBF;
    constexpr auto Iolbf = _IOLBF;
    constexpr auto Ionbf = _IONBF;
    constexpr auto SeekSet = SEEK_SET;
    constexpr auto SeekCur = SEEK_CUR;
    constexpr auto SeekEnd = SEEK_END;
    constexpr auto TmpMax = TMP_MAX;
    constexpr auto Ltmpnam = L_tmpnam; 
}

#undef EOF
#undef FOPEN_MAX
#undef FILENAME_MAX
#undef BUFSIZ
#undef _IOFBF
#undef _IOLBF
#undef _IONBF
#undef SEEK_SET
#undef SEEK_CUR
#undef SEEK_END
#undef TMP_MAX
#undef L_tmpnam

/**
 * @namespace stdx::io
 * @brief Standard library input/output operations.
 */
export namespace stdx::io {
    constexpr auto EOF = _detail::Eof;
    constexpr auto FOPEN_MAX = _detail::FopenMax;
    constexpr auto FILENAME_MAX = _detail::FilenameMax;
    constexpr auto BUFSIZ = _detail::BufSiz;
    constexpr auto _IOFBF = _detail::Iofbf;
    constexpr auto _IOLBF = _detail::Iolbf;
    constexpr auto _IONBF = _detail::Ionbf;
    constexpr auto SEEK_SET = _detail::SeekSet;
    constexpr auto SEEK_CUR = _detail::SeekCur;
    constexpr auto SEEK_END = _detail::SeekEnd;
    constexpr auto TMP_MAX = _detail::TmpMax;
    constexpr auto L_tmpnam = _detail::Ltmpnam;

    using Fpos = ::fpos_t;
    #ifdef __GLIBC__
    using Fpos64 = ::fpos64_t;
    #else
    // `fpos64_t` is a glibc large-file-support extension; on macOS, the BSDs and
    // Windows `fpos_t` is already 64-bit, so there is no distinct 64-bit type.
    using Fpos64 = ::fpos_t;
    #endif

    FILE* popen(const char* command, const char* mode) noexcept {
        #ifdef _WIN32
        return ::_popen(command, mode);
        #else
        return ::popen(command, mode);
        #endif
    }

    int pclose(FILE* stream) noexcept {
        #ifdef _WIN32
        return ::_pclose(stream);
        #else
        return ::pclose(stream);
        #endif
    }
}