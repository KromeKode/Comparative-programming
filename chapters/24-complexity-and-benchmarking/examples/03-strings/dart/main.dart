// Builds the text "0,1,2,...," of n numbers two ways, for each n on a line of its input:
// with s += piece, and with a StringBuffer. It prints the length on stdout, and how long
// each way took on stderr. Each way runs once: a run that takes milliseconds is far
// above the clock's resolution, and doubling n shows the growth.
import 'dart:convert';
import 'dart:io';

const maxN = 1000000;

/// A String can't change, so s += piece makes a new one, with a copy of all of s.
String byAdding(int n) {
  var s = '';
  for (var i = 0; i < n; i++) {
    s += '$i,';
  }
  return s;
}

/// A StringBuffer keeps the pieces, and toString() copies them into one String.
String byBuilding(int n) {
  final buffer = StringBuffer();
  for (var i = 0; i < n; i++) {
    buffer.write('$i,');
  }
  return buffer.toString();
}

/// What build(n) gives, and how long it took, in milliseconds.
(String, double) timed(String Function(int) build, int n) {
  final watch = Stopwatch()..start();
  final text = build(n);
  return (text, watch.elapsedMicroseconds / 1000);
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
      stderr.writeln('strings: line ${index + 1}: not a size from 1 to $maxN');
      status = 1;
      continue;
    }
    final (added, addingMs) = timed(byAdding, n);
    final (built, buildingMs) = timed(byBuilding, n);
    if (added != built) throw StateError('n=$n: the two ways differ');
    print('n=$n: ${added.length} characters, the same both ways');
    stderr.writeln(
      'n=$n: adding ${addingMs.toStringAsFixed(1)} ms, '
      'building ${buildingMs.toStringAsFixed(1)} ms',
    );
  }
  exitCode = status;
}
