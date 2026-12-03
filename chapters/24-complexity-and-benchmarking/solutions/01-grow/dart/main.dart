// Works out what a growable list does while n items are pushed onto it, one at a time,
// for each policy and n on a line of its input: how many times it grows, how many items
// it copies, and how much room is left over.
import 'dart:convert';
import 'dart:io';
import 'dart:math';

const maxValue = 1000000;
const policies = ['c++', 'rust', 'java', 'python', 'v8'];

/// The capacity that a full list of this capacity grows to when one more is pushed.
int grown(String policy, int k, int capacity) {
  final needed = capacity + 1;
  return switch (policy) {
    'c++' => max(2 * capacity, 1), // libstdc++'s std::vector
    'rust' => max(2 * capacity, 4), // Vec, of items of 8 bytes
    // ArrayList, made empty
    'java' => capacity > 0 ? capacity + capacity ~/ 2 : 10,
    'python' => (needed + (needed >> 3) + 6) & ~3, // list
    'v8' => needed + (needed >> 1) + 16, // JavaScript's arrays, in V8
    _ => capacity + k, // add
  };
}

final digits = RegExp(r'^[0-9]+$');

/// The field as a whole number from 1 to maxValue, or 0. Not int.parse(field), which
/// takes "+5" and " 12".
int whole(String field) {
  if (!digits.hasMatch(field) || field.length > 7) return 0;
  final n = int.parse(field);
  return n <= maxValue ? n : 0;
}

/// The line for one policy and n, or throws a FormatException with what's wrong.
String describe(List<String> fields) {
  const shape = 'expected POLICY N, or add K N';
  var k = 0;
  var name = fields[0];
  if (fields[0] == 'add') {
    if (fields.length != 3) throw const FormatException(shape);
    k = whole(fields[1]);
    if (k == 0) {
      throw const FormatException(
        'K must be a whole number from 1 to $maxValue',
      );
    }
    name = 'add $k';
  } else if (fields.length != 2) {
    throw const FormatException(shape);
  } else if (!policies.contains(fields[0])) {
    throw FormatException('unknown policy "${fields[0]}"');
  }
  final n = whole(fields.last);
  if (n == 0) {
    throw const FormatException('N must be a whole number from 1 to $maxValue');
  }

  // It grows when a push finds it full, and then copies everything it holds.
  var (capacity, growths, copies, most) = (0, 0, 0, 0);
  while (capacity < n) {
    copies += capacity;
    most = capacity;
    growths++;
    capacity = grown(fields[0], k, capacity);
  }
  // copies / n, rounded half up
  final hundredths = (200 * copies + n) ~/ (2 * n);
  final cents = '${hundredths % 100}'.padLeft(2, '0');
  return '$name $n: $growths ${growths == 1 ? 'growth' : 'growths'}, '
      '$copies ${copies == 1 ? 'copy' : 'copies'} '
      '(${hundredths ~/ 100}.$cents per item, at most $most in one push), '
      '${capacity - n} unused';
}

/// Spaces and tabs only: RegExp(r'\s+') would also split at U+00A0, a no-break
/// space.
final separator = RegExp(r'[ \t]+');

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
    final fields = [
      for (final field in line.split(separator))
        if (field.isNotEmpty) field,
    ];
    if (fields.isEmpty) continue;
    try {
      print(describe(fields));
    } on FormatException catch (err) {
      stderr.writeln('grow: line ${index + 1}: ${err.message}');
      status = 1;
    }
  }
  exitCode = status;
}
