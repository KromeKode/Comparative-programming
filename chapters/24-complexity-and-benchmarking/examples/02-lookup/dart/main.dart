// Times looking numbers up in a List and in a Set, for each n on a line of its input: n
// numbers from the Park-Miller generator, and 1,000 lookups, half of them for numbers
// that are there. It prints how many each found on stdout, and the median time per
// lookup on stderr, since the times change from run to run and the counts don't.
//
// measure() is a small benchmark harness: it runs the work for a while before timing
// it, times enough runs at once that the clock's resolution doesn't matter, takes
// several samples, and reports the median.
import 'dart:convert';
import 'dart:io';

const maxN = 1000000;
const probes = 1000;
// Runs first, so that the VM compiles the code that's run most.
const warmUpUs = 100000;
// Each sample at least this, far above the clock's resolution.
const sampleUs = 10000;
const samples = 7;

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
List<int> numbers(int n) {
  var state = 1;
  return [for (var i = 0; i < n; i++) state = state * 48271 % 2147483647];
}

/// The median time of a batch in nanoseconds, the spread of the samples as a fraction
/// of it, and what every batch found.
typedef Measured = ({double medianNs, double spread, int found});

/// Times run(), which does one batch of work and returns what it found, and checks what
/// it found each time. A Stopwatch counts the VM's monotonic clock, which never goes
/// back, unlike DateTime.now().
Measured measure(int Function() run) {
  final expected = run();
  void runOnce() {
    final got = run();
    if (got != expected) throw StateError('found $expected, then $got');
  }

  final watch = Stopwatch()..start();
  while (watch.elapsedMicroseconds < warmUpUs) {
    runOnce();
  }
  var reps = 1;
  for (;;) {
    // double the runs in a sample until it takes long enough
    watch.reset();
    for (var r = 0; r < reps; r++) {
      runOnce();
    }
    if (watch.elapsedMicroseconds >= sampleUs) break;
    reps *= 2;
  }
  final times = <double>[];
  for (var s = 0; s < samples; s++) {
    watch.reset();
    for (var r = 0; r < reps; r++) {
      runOnce();
    }
    times.add(watch.elapsedMicroseconds * 1000 / reps);
  }
  times.sort();
  final median = times[samples ~/ 2];
  return (
    medianNs: median,
    spread: (times.last - times.first) / 2 / median,
    found: expected,
  );
}

void report(int n) {
  final items = numbers(n);
  final itemSet = items.toSet();
  // Every other one is in items, and the rest are larger than any of them.
  final wanted = [
    for (var i = 0; i < probes; i++)
      i % 2 == 0 ? items[i * 7919 % n] : (1 << 31) + i,
  ];
  final inList = measure(() => wanted.where(items.contains).length);
  final inSet = measure(() => wanted.where(itemSet.contains).length);
  print('n=$n: list found ${inList.found}, set found ${inSet.found}');
  String show(Measured m) =>
      '${(m.medianNs / probes).toStringAsFixed(1)} ns '
      '±${(m.spread * 100).toStringAsFixed(0)}%';
  stderr.writeln('n=$n: list ${show(inList)}, set ${show(inSet)} per lookup');
}

final digits = RegExp(r'^[0-9]+$');

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  var status = 0;
  for (final (index, text) in lines.indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    if (line.isEmpty) continue;
    // Not int.parse(line), which takes " 12" and "+5". The length check keeps a long run
    // of digits from overflowing.
    final n = digits.hasMatch(line) && line.length <= 7 ? int.parse(line) : 0;
    if (n < 1 || n > maxN) {
      stderr.writeln('lookup: line ${index + 1}: not a size from 1 to $maxN');
      status = 1;
      continue;
    }
    report(n);
  }
  exitCode = status;
}
