// Compares two files of Go benchmark results: for each benchmark, the median time in
// each, how far the times spread, and whether the change is more than noise.
import 'dart:io';
import 'dart:math';

const mostRuns = 20;
const units = ['ns', 'µs', 'ms', 's'];

/// A problem with a file, which stops the program.
class Problem implements Exception {
  final String message;
  Problem(this.message);
}

final digits = RegExp(r'^[0-9]+$');

/// Not double.tryParse alone, which takes "1e3", "Infinity", and " 5".
final number = RegExp(r'^[0-9]+(\.[0-9]+)?$');

/// The ns/op of a result's fields after its name, or null if they aren't a result.
double? timePerOp(List<String> fields) {
  if (fields.length < 3 ||
      fields.length.isEven ||
      !digits.hasMatch(fields[0])) {
    return null;
  }
  final times = <double>[];
  for (var i = 1; i < fields.length; i += 2) {
    if (!number.hasMatch(fields[i])) return null;
    if (fields[i + 1] == 'ns/op') times.add(double.parse(fields[i]));
  }
  return times.length == 1 && times[0] > 0 ? times[0] : null;
}

/// Spaces and tabs only: RegExp(r'\s+') would also split at U+00A0, a no-break
/// space.
final separator = RegExp(r'[ \t]+');

/// Each benchmark's times, in the order the file first has them, which a Map keeps.
Map<String, List<double>> read(String path) {
  final String contents;
  try {
    contents = File(path).readAsStringSync();
  } on FileSystemException {
    throw Problem("$path: can't read it");
  }
  final results = <String, List<double>>{};
  for (final (index, text) in contents.split('\n').indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    final fields = [
      for (final field in line.split(separator))
        if (field.isNotEmpty) field,
    ];
    // Go prints a name on its own before its result when it runs with -v.
    if (fields.length < 2 || !fields[0].startsWith('Benchmark')) continue;
    final time = timePerOp(fields.sublist(1));
    if (time == null) {
      throw Problem('$path:${index + 1}: not a benchmark result');
    }
    final name = fields[0].substring('Benchmark'.length);
    final times = results.putIfAbsent(name, () => []);
    if (times.length == mostRuns) {
      throw Problem(
        '$path:${index + 1}: more than $mostRuns results for $name',
      );
    }
    times.add(time);
  }
  if (results.isEmpty) throw Problem('$path: no benchmark results');
  return results;
}

double median(List<double> times) {
  final ordered = [...times]..sort();
  final middle = ordered.length ~/ 2;
  if (ordered.length.isOdd) return ordered[middle];
  return (ordered[middle - 1] + ordered[middle]) / 2;
}

/// ns to three significant digits, in the largest unit that it's at least 1 of.
String duration(double ns) {
  // dart:math has no log10, so this is off by a little, but rounding to 1000 makes up
  // for that.
  var exponent = (log(ns) / ln10).floor();
  // 100 to 999, or 1000 if it rounded up
  var digits = (ns / pow(10, exponent - 2)).round();
  if (digits == 1000) {
    digits = 100;
    exponent += 1;
  }
  final unit = (exponent ~/ 3).clamp(0, units.length - 1);
  final places = 3 * unit + 2 - exponent; // after the "."
  if (places <= 0) return '${digits * pow(10, -places).toInt()}${units[unit]}';
  final text = '$digits'.padLeft(places + 1, '0');
  final whole = text.length - places;
  return '${text.substring(0, whole)}.${text.substring(whole)}${units[unit]}';
}

String summary(List<double> times) {
  final middle = median(times);
  final spread =
      max(middle - times.reduce(min), times.reduce(max) - middle) /
      middle *
      100;
  return '${duration(middle)} ± ${spread.toStringAsFixed(0)}%';
}

/// The chance, as ways over all ways, of choosing older.length of all the times so
/// that their ranks add up to at least as far from the middle as the older times' do.
(int, int) chance(List<double> older, List<double> newer) {
  final together = [...older, ...newer]..sort();
  final count = together.length;
  // Each time's rank, doubled so that the mean of a tie's ranks is a whole number.
  final rank = <double, int>{};
  for (var index = 0; index < count;) {
    var last = index; // ranks index + 1 to last
    while (last < count && together[last] == together[index]) {
      last++;
    }
    rank[together[index]] = index + 1 + last;
    index = last;
  }
  final picks = older.length;
  final middle = picks * (count + 1);
  final far = (older.fold(0, (sum, time) => sum + rank[time]!) - middle).abs();
  // ways[j][s]: the ways to choose j of the times so far whose ranks add up to s.
  final most = count * (count + 1);
  final ways = [for (var j = 0; j <= picks; j++) List.filled(most + 1, 0)];
  ways[0][0] = 1;
  for (final time in together) {
    final step = rank[time]!;
    for (var chosen = picks; chosen > 0; chosen--) {
      final (below, row) = (ways[chosen - 1], ways[chosen]);
      for (var total = most; total >= step; total--) {
        row[total] += below[total - step];
      }
    }
  }
  var (farEnough, all) = (0, 0);
  for (final (total, n) in ways[picks].indexed) {
    all += n;
    if ((total - middle).abs() >= far) farEnough += n;
  }
  return (farEnough, all);
}

/// The delta and the p and n for a benchmark in both files.
(String, String) compare(List<double> older, List<double> newer) {
  final (ways, all) = chance(older, newer);
  var delta = '~';
  if (20 * ways <= all) {
    // p <= 0.05
    final was = median(older);
    final change = (median(newer) - was) / was * 100;
    delta = '${change >= 0 ? '+' : ''}${change.toStringAsFixed(2)}%';
  }
  final thousandths = (2000 * ways + all) ~/ (2 * all); // p, rounded half up
  final p = '${thousandths ~/ 1000}.${'${thousandths % 1000}'.padLeft(3, '0')}';
  return (delta, '(p=$p n=${older.length}+${newer.length})');
}

/// length counts UTF-16 code units, and an emoji is two. runes counts code points.
int characters(String text) => text.runes.length;

void main(List<String> args) {
  if (args.length != 2) {
    stderr.writeln('usage: benchcmp OLD NEW');
    exitCode = 2;
    return;
  }
  final Map<String, List<double>> older, newer;
  try {
    older = read(args[0]);
    newer = read(args[1]);
  } on Problem catch (problem) {
    stderr.writeln('benchcmp: ${problem.message}');
    exitCode = 1;
    return;
  }

  final rows = [
    ['name', 'old time/op', 'new time/op', 'delta', ''],
  ];
  for (final MapEntry(key: name, value: times) in older.entries) {
    if (newer[name] case final same?) {
      final (delta, p) = compare(times, same);
      rows.add([name, summary(times), summary(same), delta, p]);
    } else {
      rows.add([name, summary(times), '-', '', '']);
    }
  }
  for (final MapEntry(key: name, value: times) in newer.entries) {
    if (!older.containsKey(name)) rows.add([name, '-', summary(times), '', '']);
  }
  final widths = [
    for (var column = 0; column < 4; column++)
      rows.map((row) => characters(row[column]) + 2).reduce(max),
  ];
  for (final row in rows) {
    // padRight() pads to a number of code units.
    final line = StringBuffer();
    for (var column = 0; column < 4; column++) {
      line
        ..write(row[column])
        ..write(' ' * (widths[column] - characters(row[column])));
    }
    line.write(row[4]);
    print(line.toString().replaceFirst(RegExp(r' +$'), ''));
  }
}
