// For each line of its input, makes a stream of pseudo-random values and finds its
// repeats: how many there are, the longest run with none, the most common value, and
// how many different values there are in each window of the stream.
import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

const mostValues = 1000000;
const modulus = 2147483647; // 2^31 - 1, a prime

/// The values that a Park-Miller generator makes from seed, each modulo m. They're
/// below 2^31 - 1, so an Int32List holds them.
Int32List stream(int n, int m, int seed) {
  final values = Int32List(n);
  var state = seed;
  for (var i = 0; i < n; i++) {
    state = state * 48271 % modulus;
    values[i] = state % m;
  }
  return values;
}

/// Where the first of the longest runs with no repeat starts and ends, counting from
/// 0. Each value moves the end of a run on by one, and the start past the last time
/// that value came, if that's in the run, so it takes one step for each value.
(int, int) longestRun(Int32List values) {
  final last = <int, int>{};
  var (start, bestStart, bestEnd) = (0, 0, 0);
  for (var end = 0; end < values.length; end++) {
    final before = last[values[end]] ?? -1;
    if (before >= start) start = before + 1;
    last[values[end]] = end;
    if (end - start > bestEnd - bestStart) (bestStart, bestEnd) = (start, end);
  }
  return (bestStart, bestEnd);
}

/// The fewest and the most different values in w values in a row. As the window
/// moves on by one, one value comes in and one goes out, so it keeps a count of each.
(int, int) windows(Int32List values, int w) {
  final counts = <int, int>{};
  var (different, fewest, most) = (0, w, 0);
  for (var i = 0; i < values.length; i++) {
    final count = counts.update(values[i], (n) => n + 1, ifAbsent: () => 1);
    if (count == 1) different++;
    if (i >= w && counts.update(values[i - w], (n) => n - 1) == 0) different--;
    if (i >= w - 1)
      (fewest, most) = (min(fewest, different), max(most, different));
  }
  return (fewest, most);
}

String report(int n, int m, int w, int seed) {
  final values = stream(n, m, seed);
  final (start, end) = longestRun(values);
  final counts = <int, int>{};
  for (final value in values) {
    counts.update(value, (n) => n + 1, ifAbsent: () => 1);
  }
  // The most times, and then the smallest value.
  var (common, times) = (-1, 0);
  for (final MapEntry(key: value, value: count) in counts.entries) {
    if (count > times || count == times && value < common) {
      (common, times) = (value, count);
    }
  }
  final (fewest, most) = windows(values, w);
  return 'n=$n m=$m w=$w seed=$seed\n'
      '  repeats: ${n - counts.length}\n'
      '  longest run with no repeat: ${end - start + 1}, '
      'from ${start + 1} to ${end + 1}\n'
      '  most common value: $common, $times ${times == 1 ? 'time' : 'times'}\n'
      '  different values in a window: $fewest to $most';
}

final digits = RegExp(r'^[0-9]{1,10}$');

/// The field as a whole number, or -1. Not int.parse(field), which takes "+5" and
/// " 12".
int whole(String field) => digits.hasMatch(field) ? int.parse(field) : -1;

/// Spaces and tabs only: RegExp(r'\s+') would also split at U+00A0, a no-break
/// space.
final separator = RegExp(r'[ \t]+');

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  var status = 0;
  final out = StringBuffer();
  for (final (index, text) in lines.indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    final fields = [
      for (final field in line.split(separator))
        if (field.isNotEmpty) field,
    ];
    if (fields.isEmpty) continue;
    final [n, m, w, seed] = fields.length == 4
        ? fields.map(whole).toList()
        : [-1, -1, -1, -1];
    final fits =
        1 <= n && n <= mostValues && 1 <= m && m <= modulus && 1 <= w && w <= n;
    if (fits && 1 <= seed && seed < modulus) {
      out.writeln(report(n, m, w, seed));
    } else {
      stderr.writeln('repeats: line ${index + 1}: expected N M W SEED');
      status = 1;
    }
  }
  stdout.write(out);
  exitCode = status;
}
