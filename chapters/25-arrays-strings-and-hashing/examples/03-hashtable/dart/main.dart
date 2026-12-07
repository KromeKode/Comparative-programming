// Counts the words of its input with a hash table of its own: an array of buckets, each
// a chain of the entries whose keys hash to it. It builds two tables, one with FNV-1a
// and one with a poor hash, the sum of the bytes, and prints the most common words, and
// how long the chains got with each.
import 'dart:convert';
import 'dart:io';

const firstBuckets = 8;
const shown = 5;

/// The 32-bit FNV-1a hash: for each byte, mix it in with xor, then multiply. A String
/// is UTF-16 inside, so this hashes its UTF-8 bytes, as the other languages do. A Dart
/// int has 64 bits, so & keeps the low 32 bits of the product.
int fnv1a(String key) {
  var h = 2166136261;
  for (final b in utf8.encode(key)) {
    h = ((h ^ b) * 16777619) & 0xFFFFFFFF;
  }
  return h;
}

/// A poor hash: words with the same letters, in any order, add up the same.
int byteSum(String key) => utf8.encode(key).fold(0, (h, b) => h + b);

class Entry {
  final String key;
  var count = 1;
  final int first; // where the word first appeared, to break ties
  Entry(this.key, this.first);
}

/// A hash table that counts keys. Each bucket is a list of the entries whose hash picks
/// it, and the table doubles its buckets when there are more keys than buckets.
class ChainedTable {
  final int Function(String) hash;
  var buckets = List.generate(firstBuckets, (_) => <Entry>[]);
  var size = 0;

  ChainedTable(this.hash);

  /// The number of buckets is a power of two, so the hash's low bits pick one:
  /// h & (n - 1) is h % n, without a division.
  List<Entry> bucket(String key) => buckets[hash(key) & (buckets.length - 1)];

  void add(String key, int position) {
    final chain = bucket(key);
    for (final entry in chain) {
      if (entry.key == key) {
        entry.count++;
        return;
      }
    }
    chain.add(Entry(key, position));
    size++;
    if (size > buckets.length) grow();
  }

  /// Every key's bucket depends on how many buckets there are, so every entry moves.
  /// It's O(n), but it happens each time the size doubles, so it adds O(1) to each add
  /// on average, as with a growing list.
  void grow() {
    final old = buckets;
    buckets = List.generate(2 * old.length, (_) => <Entry>[]);
    for (final entry in old.expand((chain) => chain)) {
      bucket(entry.key).add(entry);
    }
  }

  String report(String name) {
    var used = 0, longest = 0, steps = 0;
    for (final chain in buckets) {
      if (chain.isNotEmpty) used++;
      if (chain.length > longest) longest = chain.length;
      // Finding the k-th key of a chain looks at k entries, so finding all the keys in
      // a chain of n takes 1 + 2 + ... + n steps.
      steps += chain.length * (chain.length + 1) ~/ 2;
    }
    return '$name: ${buckets.length} buckets, $used in use, longest chain $longest, '
        '$steps ${steps == 1 ? 'step' : 'steps'} to find every word';
  }
}

Future<void> main() async {
  // The input is UTF-8, and the tables hash the bytes of each word.
  final text = await utf8.decodeStream(stdin);
  final words = text.split(RegExp(r'[ \t\r\n]+')).where((w) => w.isNotEmpty);
  final good = ChainedTable(fnv1a), poor = ChainedTable(byteSum);
  var count = 0;
  for (final word in words) {
    good.add(word, count);
    poor.add(word, count);
    count++;
  }

  final out = StringBuffer('words: $count, different: ${good.size}\n');
  final ranked = good.buckets.expand((chain) => chain).toList()
    // Most common first, and of words as common, the one that appeared first.
    ..sort(
      (a, b) =>
          a.count != b.count ? b.count - a.count : a.first.compareTo(b.first),
    );
  if (ranked.isNotEmpty) {
    final shownWords = ranked.take(shown).map((e) => '${e.key} (${e.count})');
    out.writeln('most common: ${shownWords.join(', ')}');
  }
  out
    ..writeln(good.report('FNV-1a'))
    ..writeln(poor.report('sum of bytes'));
  stdout.write(out);
}
