/**
 * @file stdx.main.cppm
 * @module stdx:main
 * @brief Module file for standard library extensions.
 *
 * This file contains everything that is included as an *.inl file.
 */

module;

#include <version>

#ifdef _MSC_VER
#include <chrono>
#include <charconv>
#endif

#include "Macros.hpp"

export module stdx:main;

#ifdef STDLIBX_EXPORT_IMPORT_STD
export import std;
#else
import std;
#endif

export import :constants;

import :foundation;
import :exec;
import :gsl;
import :os;

namespace stdx {
    namespace core {}
    namespace literals {}
}

using namespace stdx::core;
using namespace stdx::literals;

#include "stdx/meta/type_traits.inl"
#include "stdx/meta/fixed_string.inl"
#include "stdx/meta/specialization.inl"
#include "stdx/meta/typeindex.inl"

#include "stdx/rtti/typeinfo.inl"

#include "stdx/text/text_encoding.inl"

#include "stdx/core/annotations.inl"
#include "stdx/core/any.inl"
#include "stdx/core/array.inl"
#include "stdx/core/bit.inl"
#include "stdx/core/clocale.inl"
#include "stdx/core/compare.inl"
#include "stdx/core/concepts.inl"
#include "stdx/core/contracts.inl"
#include "stdx/core/exception.inl"
#include "stdx/core/expected.inl"
#include "stdx/core/functional.inl"
#include "stdx/core/initializer_list.inl"
#include "stdx/core/iterator.inl"
#include "stdx/core/limits.inl"
#include "stdx/core/locale.inl"
#include "stdx/core/mdspan.inl"
#include "stdx/core/optional.inl"
#include "stdx/core/sequence.inl"
#include "stdx/core/span.inl"
#include "stdx/core/system_error.inl"
#include "stdx/core/tags.inl"
#include "stdx/core/tuple.inl"
#include "stdx/core/variant.inl"

#include "stdx/process/csignal.inl"
#include "stdx/process/cstdlib.inl"

#include "stdx/fmt/charconv.inl"
#include "stdx/fmt/cinttypes.inl"
#include "stdx/fmt/format.inl"

#include "stdx/collections/deque.inl"
#include "stdx/collections/vector.inl"
#include "stdx/collections/bitset.inl"
#include "stdx/collections/colony.inl"
#include "stdx/collections/flat_map.inl"
#include "stdx/collections/flat_set.inl"
#include "stdx/collections/hash_map.inl"
#include "stdx/collections/hash_set.inl"
#include "stdx/collections/linked_list.inl"
#include "stdx/collections/queue.inl"
#include "stdx/collections/singly_linked_list.inl"
#include "stdx/collections/stack.inl"
#include "stdx/collections/static_vector.inl"
#include "stdx/collections/tree_map.inl"
#include "stdx/collections/tree_set.inl"
#include "stdx/collections/valarray.inl"

#include "stdx/debug/source_location.inl"
#include "stdx/debug/stacktrace.inl"

#include "stdx/future/future.inl"

#include "stdx/ranges/algorithm.inl"
#include "stdx/ranges/functional.inl"
#include "stdx/ranges/generator.inl"
#include "stdx/ranges/iterator.inl"
#include "stdx/ranges/memory.inl"
#include "stdx/ranges/ranges.inl"
#include "stdx/ranges/random.inl"

#include "stdx/meta/meta.inl"
#include "stdx/collections/enum_set.inl"
#include "stdx/collections/enum_map.inl"
#include "stdx/meta/reflect.inl"

#include "stdx/exec/execution.inl"
#include "stdx/exec/coroutine.inl"
#include "stdx/exec/senders.inl"
#include "stdx/exec/parallel_scheduler.inl"
#include "stdx/exec/task.inl"

#include "stdx/core/throws.inl"
#include "stdx/core/ops.inl"

#include "stdx/sys/runtime.inl"

#include "stdx/debug/debuggers.inl"

#include "stdx/math/ratio.inl"

#include "stdx/time/ctime.inl"
#include "stdx/time/time.inl"

#include "stdx/thread/hazard_pointer.inl"
#include "stdx/thread/stop_token.inl"
#include "stdx/thread/thread.inl"

#include "stdx/exec/flow.inl"

#include "stdx/os/unix.constants.inl"
#include "stdx/os/darwin.constants.inl"
#include "stdx/os/linux.constants.inl"
#include "stdx/os/win32.constants.inl"

#include "stdx/util/algorithm.inl"
#include "stdx/util/cstdlib.inl"
#include "stdx/util/numeric.inl"
#include "stdx/util/utility.inl"

#include "stdx/alloc/cstdlib.inl"
#include "stdx/alloc/memory.inl"
#include "stdx/alloc/new.inl"
#include "stdx/alloc/scoped_allocator.inl"

#include "stdx/core/character.unicode_block.inl"
#include "stdx/core/character.unicode_names.inl"
#include "stdx/core/character.unicode_script.inl"
#include "stdx/core/numbers.inl"

#include "stdx/fmt/printf_format.inl"

#include "stdx/fs/fs.inl"

#include "stdx/text/cctype.inl"
#include "stdx/text/charconv.inl"
#include "stdx/text/cstdlib.inl"
#include "stdx/text/cuchar.inl"
#include "stdx/text/cwchar.inl"
#include "stdx/text/cwctype.inl"
#include "stdx/text/regex.inl"
#include "stdx/text/string/cstring.inl"
#include "stdx/text/string/string.inl"
#include "stdx/text/wide.inl"

#include "stdx/mem/cstring.inl"
#include "stdx/mem/cwchar.inl"
#include "stdx/mem/memory.inl"
#include "stdx/mem/new.inl"

#include "stdx/io/cwchar.inl"
#include "stdx/io/fstream.inl"
#include "stdx/io/iomanip.inl"
#include "stdx/io/ios.inl"
#include "stdx/io/iosfwd.inl"
#include "stdx/io/istream.inl"
#include "stdx/io/ostream.inl"
#include "stdx/io/iostream.inl"
#include "stdx/io/spanstream.inl"
#include "stdx/io/sstream.inl"
#include "stdx/io/streambuf.inl"
#include "stdx/io/string.inl"
#include "stdx/io/syncstream.inl"

#include "stdx/time/time.outputstream.inl"

#include "stdx/core/environment.inl"

#include "stdx/core/locale_pieces.inl"

#include "stdx/random/random.inl"

#include "stdx/math/algorithm.inl"
#include "stdx/math/bit.inl"
#include "stdx/math/cfenv.inl"
#include "stdx/math/cmath.inl"
#include "stdx/math/complex.inl"
#include "stdx/math/linalg.inl"
#include "stdx/math/numbers.inl"
#include "stdx/math/numeric.inl"
#include "stdx/math/quaternion.inl"
#include "stdx/math/random.inl"

#include "stdx/core/math.inl"

#include "stdx/math/biginteger.inl"
#include "stdx/math/bigdecimal.inl"

#include "stdx/io/byte_buffer.inl"
#include "stdx/io/cstdio.inl"
#include "stdx/io/print.inl"

#include "stdx/pmr/collections.inl"
#include "stdx/pmr/generator.inl"
#include "stdx/pmr/memory.inl"
#include "stdx/pmr/memory_resource.inl"
#include "stdx/pmr/stacktrace.inl"
#include "stdx/pmr/regex.inl"
#include "stdx/pmr/string.inl"

#include "stdx/compiler/annotations.inl"
#include "stdx/compiler/attributes.inl"

#include "stdx/core/random.inl"

#include "stdx/simd/simd.inl"

#include "stdx/sync/atomic.inl"
#include "stdx/sync/barrier.inl"
#include "stdx/sync/condition_variable.inl"
#include "stdx/sync/latch.inl"
#include "stdx/sync/mutex.inl"
#include "stdx/sync/rcu.inl"
#include "stdx/sync/semaphore.inl"
#include "stdx/sync/shared_mutex.inl"

#include "stdx/core/system.inl"
#include "stdx/core/uuid.inl"

#include "stdx/io/scanner.inl"

#include "stdx/ranges/query.inl"

#include "stdx/fs/glob.inl"

#include "stdx/process/exit.inl"
#include "stdx/net/reactor.task.inl"
#include "stdx/process/process.inl"
#include "stdx/process/process.builder.inl"

#include "stdx/time/chrono.inl"
#include "stdx/time/format.inl"

#include "stdx/inject/annotations.inl"
#include "stdx/inject/key.inl"
#include "stdx/inject/injector.inl"

#include "stdx/net/address.inl"
#include "stdx/net/exceptions.inl"
#include "stdx/net/socket.inl"
#include "stdx/net/uri.inl"
#include "stdx/net/resolver.inl"
#include "stdx/net/poller.inl"
#include "stdx/net/stream.inl"
#include "stdx/net/tcp.inl"
#include "stdx/net/udp.inl"
#include "stdx/net/reactor.inl"
#include "stdx/net/async.inl"

#include "stdx/util/argparse.inl"
#include "stdx/util/argparse.annotations.inl"
#include "stdx/util/logging/level.inl"
#include "stdx/util/logging/sinks.inl"
#include "stdx/util/logging/logger.inl"

#include "stdx/data/annotations.inl"

#include "stdx/data/read_file.inl"

#include "stdx/data/json/exceptions.inl"
#include "stdx/data/json/value.inl"
#include "stdx/data/json/parser.inl"
#include "stdx/data/json/serializer.inl"
#include "stdx/data/json/pointer.inl"
#include "stdx/data/json/serde.inl"
#include "stdx/data/json/builder.inl"
#include "stdx/data/json/formatter.inl"

#include "stdx/data/csv/exceptions.inl"
#include "stdx/data/csv/value.inl"
#include "stdx/data/csv/parser.inl"
#include "stdx/data/csv/serializer.inl"
#include "stdx/data/csv/serde.inl"
#include "stdx/data/csv/formatter.inl"

#include "stdx/data/toml/exceptions.inl"
#include "stdx/data/toml/value.inl"
#include "stdx/data/toml/parser.inl"
#include "stdx/data/toml/serializer.inl"
#include "stdx/data/toml/serde.inl"
#include "stdx/data/toml/formatter.inl"

#include "stdx/test/assertions.inl"
#include "stdx/test/runner.inl"
#include "stdx/test/annotations.inl"
#include "stdx/test/discovery.inl"

#include "stdx/audio/exceptions.inl"

#include "stdx/audio/sampled/format.inl"
#include "stdx/audio/sampled/device.inl"
#include "stdx/audio/sampled/line.inl"
#include "stdx/audio/sampled/stream.inl"
#include "stdx/audio/sampled/wav.inl"
#include "stdx/audio/sampled/aiff.inl"
#include "stdx/audio/sampled/system.inl"
#include "stdx/audio/sampled/audio_file.inl"
#include "stdx/audio/sampled/clip.inl"

#include "stdx/audio/midi/message.inl"
#include "stdx/audio/midi/ump.inl"
#include "stdx/audio/midi/midi_ci.inl"
#include "stdx/audio/midi/device.inl"
#include "stdx/audio/midi/sequence.inl"
#include "stdx/audio/midi/sequencer.inl"
#include "stdx/audio/midi/smf.inl"
#include "stdx/audio/midi/clip.inl"
#include "stdx/audio/midi/soft_sequencer.inl"
#include "stdx/audio/midi/soundbank.inl"
#include "stdx/audio/midi/synthesizer.inl"
#include "stdx/audio/midi/system.inl"
#include "stdx/audio/midi/dispatch.inl"
