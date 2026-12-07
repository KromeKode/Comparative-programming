// Finds a pattern, the first line of its input, in each line after it, in two ways: by
// trying each place in turn, and by Rabin-Karp, which compares a rolling hash of each
// window of the line with the pattern's hash, and compares bytes only when they agree.
// Both work on the UTF-8 bytes, and the program prints where the matches are, in
// characters, and how much work each way did.
import 'dart:io';
import 'dart:typed_data';

const base = 256; // one digit for each value a byte can have
const prime = 2147483647; // 2^31 - 1, so every product fits in 64 bits

class Counts {
  var naive = 0; // bytes compared by the naive search
  var windows = 0; // windows whose hash Rabin-Karp compared
  var hits = 0; // windows whose hash was the pattern's
  var falseHits = 0; // hits whose bytes weren't the pattern's
  var checked = 0; // bytes compared by Rabin-Karp, to check its hits
}

String plural(int n, String one, String many) => '$n ${n == 1 ? one : many}';

/// Where pattern starts in text, trying each place from the left.
List<int> naive(Uint8List text, Uint8List pattern, Counts counts) {
  final found = <int>[];
  for (var i = 0; i + pattern.length <= text.length; i++) {
    var j = 0;
    while (j < pattern.length) {
      counts.naive++;
      if (text[i + j] != pattern[j]) break;
      j++;
    }
    if (j == pattern.length) found.add(i);
  }
  return found;
}

/// Where pattern starts in text, comparing hashes first.
List<int> rabinKarp(Uint8List text, Uint8List pattern, Counts counts) {
  final m = pattern.length;
  if (m > text.length) return [];
  // A window's hash is its bytes read as a number in base 256, modulo prime. top is
  // what the first byte of a window is worth: base^(m-1), modulo prime.
  var top = 1, want = 0, have = 0;
  for (var k = 0; k < m; k++) {
    if (k > 0) top = top * base % prime;
    want = (want * base + pattern[k]) % prime;
    have = (have * base + text[k]) % prime;
  }
  final found = <int>[];
  for (var i = 0; i + m <= text.length; i++) {
    if (i > 0) {
      // Roll the window one byte right: take away the byte that leaves, shift the
      // rest up a place, and add the byte that arrives. Dart's % never gives a
      // negative remainder, but adding prime first keeps the steps the same as in
      // the other languages.
      have = (have + prime - text[i - 1] * top % prime) % prime;
      have = (have * base + text[i + m - 1]) % prime;
    }
    counts.windows++;
    if (have != want) continue;
    counts.hits++;
    var j = 0;
    while (j < m) {
      counts.checked++;
      if (text[i + j] != pattern[j]) break;
      j++;
    }
    if (j == m) {
      found.add(i);
    } else {
      counts.falseHits++;
    }
  }
  return found;
}

/// How many characters the bytes hold: a byte that doesn't start with the bits 10
/// starts one.
int characters(Uint8List bytes) => bytes.where((b) => b & 0xC0 != 0x80).length;

/// The lines of the input, as views of its bytes, without their \n or \r\n.
List<Uint8List> lines(Uint8List input) {
  final out = <Uint8List>[];
  var start = 0;
  while (start < input.length) {
    var end = input.indexOf(10, start);
    if (end == -1) end = input.length;
    if (end > start && input[end - 1] == 13) {
      out.add(Uint8List.sublistView(input, start, end - 1));
    } else {
      out.add(Uint8List.sublistView(input, start, end));
    }
    start = end + 1;
  }
  return out;
}

Future<void> main() async {
  // stdin is a stream of chunks of bytes; a BytesBuilder puts them together.
  final builder = await stdin.fold(BytesBuilder(), (b, chunk) => b..add(chunk));
  final input = lines(builder.takeBytes());
  if (input.isEmpty || input[0].isEmpty) {
    stderr.writeln('search: line 1: expected a pattern to search for');
    exitCode = 1;
    return;
  }
  final pattern = input[0];
  final out = StringBuffer()
    ..writeln(
      'pattern: ${plural(pattern.length, 'byte', 'bytes')}, '
      '${plural(characters(pattern), 'character', 'characters')}',
    );

  final counts = Counts();
  var matches = 0, linesWith = 0;
  for (var number = 1; number < input.length; number++) {
    final line = input[number];
    final found = naive(line, pattern, counts);
    if (rabinKarp(line, pattern, counts).join() != found.join()) {
      throw StateError('line ${number + 1}: the two searches disagree');
    }
    if (found.isEmpty) continue;
    // The column of a match is one more than the characters before it.
    final columns = found.map(
      (i) => characters(Uint8List.sublistView(line, 0, i)) + 1,
    );
    out.writeln('line $number: at ${columns.join(', ')}');
    matches += found.length;
    linesWith++;
  }

  out
    ..writeln(
      '${plural(matches, 'match', 'matches')} on '
      '${plural(linesWith, 'line', 'lines')}',
    )
    ..writeln('naive: ${plural(counts.naive, 'byte', 'bytes')} compared')
    ..writeln(
      'Rabin-Karp: ${plural(counts.windows, 'window', 'windows')}, '
      '${plural(counts.hits, 'hash hit', 'hash hits')} '
      '(${counts.falseHits} false), '
      '${plural(counts.checked, 'byte', 'bytes')} compared',
    );
  stdout.write(out);
}
