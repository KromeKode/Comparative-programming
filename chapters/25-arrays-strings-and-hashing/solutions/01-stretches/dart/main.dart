// Reads a net change to look for, then a change for each day, and finds the stretches
// of days in a row whose changes add up to it: how many there are, the longest, and the
// shortest. One pass with running totals and a hash table finds them all.
import 'dart:convert';
import 'dart:io';

const maxDays = 1000000;
const limit = 1000000000; // the largest change, either way
const targetLimit = 1000000000000000; // the largest target, either way
const modulus = 2147483647; // 2^31 - 1, for Park-Miller
final whole = RegExp(r'^[ \t]*(-?[0-9]{1,10})[ \t]*$');
final targetLine = RegExp(r'^[ \t]*(-?[0-9]{1,16})[ \t]*$');
final random = RegExp(
  r'^[ \t]*random[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10})[ \t]+([0-9]{1,10})[ \t]*$',
);
const expected =
    'expected a change from -1000000000 to 1000000000, or random N SEED SPREAD';
const tooMany = 'more than 1000000 days';

/// What the map keeps for each running total: how many days so far have had it, and
/// the first and the last of them.
class Seen {
  var count = 1;
  final int first;
  int last;
  Seen(this.first) : last = first;
}

/// Adds the days that a line gives to days, and returns null, or the error.
String? addDays(String line, List<int> days) {
  final m = whole.firstMatch(line);
  if (m != null) {
    final change = int.parse(m[1]!);
    if (change.abs() > limit) return expected;
    if (days.length == maxDays) return tooMany;
    days.add(change);
    return null;
  }
  final r = random.firstMatch(line);
  if (r == null) return expected;
  final n = int.parse(r[1]!), spread = int.parse(r[3]!);
  var seed = int.parse(r[2]!);
  if (n < 1 || n > maxDays || seed < 1 || seed >= modulus || spread > limit) {
    return expected;
  }
  if (days.length + n > maxDays) return tooMany;
  for (var k = 0; k < n; k++) {
    seed = seed * 48271 % modulus;
    days.add(seed % (2 * spread + 1) - spread);
  }
  return null;
}

String stretch((int, int)? s) => switch (s) {
  null => 'none',
  (final start, final end) when start == end => 'day $start, 1 day',
  (final start, final end) => 'days $start to $end, ${end - start + 1} days',
};

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last.isEmpty) {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  final m = lines.isEmpty ? null : targetLine.firstMatch(lines[0].trimCr());
  final target = m == null ? targetLimit + 1 : int.parse(m[1]!);
  if (target.abs() > targetLimit) {
    stderr.writeln(
      'stretches: line 1: expected a net change from -1000000000000000 to '
      '1000000000000000',
    );
    exitCode = 1;
    return;
  }
  final days = <int>[];
  for (var number = 2; number <= lines.length; number++) {
    final error = addDays(lines[number - 1].trimCr(), days);
    if (error != null) {
      stderr.writeln('stretches: line $number: $error');
      exitCode = 1;
      return;
    }
  }

  // The days from i + 1 to j add up to total(j) - total(i), where total(j) is the sum
  // of the first j days. So a stretch that ends on day j and adds up to target starts
  // just after a day i whose total is total(j) - target. The map, keyed by total,
  // says how many days so far have had each total, and the first and the last of
  // them. Day 0, before the first, has a total of 0.
  final seen = {0: Seen(0)};
  var total = 0, stretches = 0;
  (int, int)? longest, shortest;
  for (var j = 1; j <= days.length; j++) {
    total += days[j - 1];
    final want = seen[total - target];
    if (want != null) {
      stretches += want.count;
      // The longest that ends here starts after the first such day, and the shortest
      // after the last. Only a longer or shorter one replaces the one found before, so
      // of those as long, the first is kept.
      if (longest == null || j - want.first > longest.$2 - longest.$1 + 1) {
        longest = (want.first + 1, j);
      }
      if (shortest == null || j - want.last < shortest.$2 - shortest.$1 + 1) {
        shortest = (want.last + 1, j);
      }
    }
    final here = seen[total];
    if (here == null) {
      seen[total] = Seen(j);
    } else {
      here
        ..count += 1
        ..last = j;
    }
  }

  stdout
    ..writeln('days: ${days.length}')
    ..writeln('stretches with a net change of $target: $stretches')
    ..writeln('longest: ${stretch(longest)}')
    ..writeln('shortest: ${stretch(shortest)}');
}

extension on String {
  /// The string without a \r at the end, from a \r\n line ending.
  String trimCr() => endsWith('\r') ? substring(0, length - 1) : this;
}
