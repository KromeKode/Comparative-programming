// Finds the longest passage that comes more than once in its input: how long it is, how
// many times it comes, and where it first does. It works on characters, not bytes, and
// finds the length with a binary search, testing each length with a rolling hash.
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

const base = 0x110000; // one more than the largest code point
const prime = 2147483647; // 2^31 - 1

// The rolling hashes of every window of a given length.
List<int> hashes(Int32List text, int length) {
  var top = 1, h = 0;
  for (var k = 0; k < length; k++) {
    if (k > 0) {
      top = top * base % prime;
    }
    h = (h * base + text[k]) % prime;
  }
  final out = [h];
  for (var i = 1; i + length <= text.length; i++) {
    // Roll the window one character right, as example 02 rolls it one byte.
    h = (h + prime - text[i - 1] * top % prime) % prime;
    h = (h * base + text[i + length - 1]) % prime;
    out.add(h);
  }
  return out;
}

// Whether the windows of a length at i and j have the same characters, which equal
// hashes make likely but don't promise.
bool same(Int32List text, int length, int i, int j) {
  for (var k = 0; k < length; k++) {
    if (text[i + k] != text[j + k]) {
      return false;
    }
  }
  return true;
}

// Whether some passage of this length comes twice.
bool repeats(Int32List text, int length) {
  final seen = <int, List<int>>{}; // hash -> starts
  final all = hashes(text, length);
  for (var i = 0; i < all.length; i++) {
    final starts = seen.putIfAbsent(all[i], () => []);
    if (starts.any((j) => same(text, length, i, j))) {
      return true;
    }
    starts.add(i);
  }
  return false;
}

// A passage: where it first starts, and how many times it comes.
class Passage {
  final int first;
  int count = 1;
  Passage(this.first);
}

// Of the passages of this length that come more than once, the one that comes first.
Passage longest(Int32List text, int length) {
  final groups = <int, List<Passage>>{}; // hash -> the passages with it
  final all = hashes(text, length);
  for (var i = 0; i < all.length; i++) {
    final group = groups.putIfAbsent(all[i], () => []);
    final found = group.where((p) => same(text, length, i, p.first));
    if (found.isNotEmpty) {
      found.first.count++;
    } else {
      group.add(Passage(i));
    }
  }
  return groups.values
      .expand((group) => group)
      .where((p) => p.count > 1)
      .reduce((a, b) => a.first < b.first ? a : b);
}

const escapes = {
  '\\': r'\\',
  '"': r'\"',
  '\n': r'\n',
  '\r': r'\r',
  '\t': r'\t',
};

String escape(String passage) =>
    passage.replaceAllMapped(RegExp(r'[\\"\n\r\t]'), (m) => escapes[m[0]]!);

String plural(int n, String one, String many) => n == 1 ? one : many;

Future<void> main() async {
  final bytes = (await stdin.fold(
    BytesBuilder(),
    (b, chunk) => b..add(chunk),
  )).takeBytes();
  // utf8.decode throws a FormatException on bad bytes, unless it's given
  // allowMalformed: true. It also drops a byte order mark at the start, so this puts it
  // back, to keep it as a character, as the other solutions do.
  String text;
  try {
    text = utf8.decode(bytes);
  } on FormatException {
    stderr.writeln("longest: the input isn't valid UTF-8");
    exitCode = 1;
    return;
  }
  if (bytes.length >= 3 &&
      bytes[0] == 0xEF &&
      bytes[1] == 0xBB &&
      bytes[2] == 0xBF) {
    text = '﻿$text';
  }
  // A \n or \r\n at the very end isn't part of the text.
  if (text.endsWith('\n')) {
    text = text.substring(0, text.length - 1);
    if (text.endsWith('\r')) {
      text = text.substring(0, text.length - 1);
    }
  }
  // A String's length and [i] count UTF-16 code units, and runes goes by code points.
  final chars = Int32List.fromList(text.runes.toList());
  final n = chars.length;
  final out = StringBuffer(
    'text: $n ${plural(n, 'character', 'characters')}\n',
  );

  // If a passage of length L comes twice, so do its first L - 1 characters, so the
  // lengths that repeat are 0 to some best. A binary search finds the best with about
  // log2(n) tests, each a pass over the text.
  var low = 0,
      high = n > 0 ? n - 1 : 0; // low repeats; nothing longer than high can
  while (low < high) {
    final mid = (low + high + 1) ~/ 2;
    if (repeats(chars, mid)) {
      low = mid;
    } else {
      high = mid - 1;
    }
  }
  if (low == 0) {
    out.writeln('longest repeat: none');
  } else {
    final best = longest(chars, low);
    out.writeln(
      'longest repeat: $low ${plural(low, 'character', 'characters')}, '
      '${best.count} times, first at ${best.first + 1}',
    );
    final passage = String.fromCharCodes(chars, best.first, best.first + low);
    out.writeln('"${escape(passage)}"');
  }
  stdout.write(out);
}
