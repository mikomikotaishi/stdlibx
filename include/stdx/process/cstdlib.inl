#pragma once

/**
 * @namespace stdx::process
 * @brief Standard library process managing operations.
 */
export namespace stdx::process {
    using std::abort;
    using std::exit;
    using std::quick_exit;
    using std::_Exit;
    using std::atexit;
    using std::at_quick_exit;
    using std::system;
    using std::getenv;
}
