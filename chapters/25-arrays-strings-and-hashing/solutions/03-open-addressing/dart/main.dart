// A hash table with open addressing: every key is in the slots array itself, and a key
// whose slot is taken goes in the next free one. It reads commands, one a line, to set,
// get, and delete keys, and to show how full the table is and where each key went.
import 'dart:convert';
import 'dart:io';

const firstCapacity = 8;
const expected = 'expected set KEY VALUE, get KEY, del KEY, stats, or dump';

// A slot is null when it's empty, or one of these.
sealed class Slot {}

class Entry extends Slot {
  final String key;
  String value;
  Entry(this.key, this.value);
}

class Tombstone extends Slot {} // what a deleted key leaves in its slot

final tombstone = Tombstone();

// The 32-bit FNV-1a hash of a key's UTF-8 bytes, as in example 03. A Dart int has 64
// bits, so & 0xFFFFFFFF keeps the low 32 bits of each product.
int fnv1a(String key) {
  var h = 2166136261;
  for (final b in utf8.encode(key)) {
    h = ((h ^ b) * 16777619) & 0xFFFFFFFF;
  }
  return h;
}

class Table {
  List<Slot?> slots = List.filled(firstCapacity, null);
  var size = 0; // how many keys are set
  var tombstones = 0;

  // The slot to look in first. The capacity is a power of two, so the hash's low bits
  // pick it.
  int start(String key) => fnv1a(key) & (slots.length - 1);

  // Looks at the slots from the key's start, one after another, around to slot 0 after
  // the last, until the key or an empty slot. Returns where it stopped, and the first
  // tombstone on the way, if there was one.
  (int, int?) find(String key) {
    final mask = slots.length - 1;
    var s = start(key);
    int? first;
    while (true) {
      switch (slots[s]) {
        case null:
          return (s, first);
        case Tombstone():
          first ??= s;
        case Entry(key: final k) when k == key:
          return (s, first);
        case Entry():
      }
      s = (s + 1) & mask;
    }
  }

  String? get(String key) => switch (slots[find(key).$1]) {
    Entry(:final value) => value,
    _ => null,
  };

  void set(String key, String value) {
    final (s, first) = find(key);
    if (slots[s] case Entry entry) {
      entry.value = value; // the key is set: change its value where it is
      return;
    }
    size++;
    if (first != null) {
      // Take the first tombstone on the way.
      slots[first] = Entry(key, value);
      tombstones--;
      return;
    }
    slots[s] = Entry(key, value);
    // Tombstones count: a table full of them has no empty slot to stop a search.
    final capacity = slots.length;
    if ((size + tombstones) * 4 > capacity * 3) {
      rebuild(size * 2 > capacity ? capacity * 2 : capacity);
    }
  }

  // Puts every key in a new list of slots, in the order of the old slots, and leaves
  // the tombstones behind.
  void rebuild(int capacity) {
    final old = slots;
    slots = List.filled(capacity, null);
    tombstones = 0;
    for (final slot in old.whereType<Entry>()) {
      var s = start(slot.key);
      while (slots[s] != null) {
        s = (s + 1) & (capacity - 1);
      }
      slots[s] = slot;
    }
  }

  bool delete(String key) {
    final (s, _) = find(key);
    if (slots[s] == null) {
      return false;
    }
    slots[s] = tombstone; // an empty slot would cut off the keys after it
    size--;
    tombstones++;
    return true;
  }

  // How many slots a get looks at for the key furthest from its start.
  int longestProbe() {
    final mask = slots.length - 1;
    var longest = 0;
    for (var s = 0; s < slots.length; s++) {
      if (slots[s] case Entry(:final key)) {
        final probe = ((s - start(key)) & mask) + 1;
        longest = probe > longest ? probe : longest;
      }
    }
    return longest;
  }
}

Future<void> main() async {
  String text;
  try {
    text = await utf8.decodeStream(stdin);
  } on FormatException {
    stderr.writeln("table: the input isn't valid UTF-8");
    exitCode = 1;
    return;
  }
  final lines = text.split('\n');
  if (lines.last.isEmpty) {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  final table = Table();
  final out = StringBuffer();
  final space = RegExp(r'[ \t]+');
  for (var i = 0; i < lines.length; i++) {
    var line = lines[i];
    if (line.endsWith('\r')) {
      line = line.substring(0, line.length - 1);
    }
    final words = line.split(space).where((w) => w.isNotEmpty).toList();
    switch (words) {
      case []:
        break; // a blank line
      case ['set', final key, final value]:
        table.set(key, value);
      case ['get', final key]:
        final value = table.get(key);
        out.writeln(value == null ? '$key is not set' : '$key = $value');
      case ['del', final key]:
        if (!table.delete(key)) {
          out.writeln('$key is not set');
        }
      case ['stats']:
        out.writeln(
          'size ${table.size}, capacity ${table.slots.length}, '
          'tombstones ${table.tombstones}, longest probe ${table.longestProbe()}',
        );
      case ['dump']:
        for (var s = 0; s < table.slots.length; s++) {
          switch (table.slots[s]) {
            case Entry(:final key, :final value):
              out.writeln('$s: $key = $value');
            case Tombstone():
              out.writeln('$s: (tombstone)');
            case null:
          }
        }
      default:
        stderr.writeln('table: line ${i + 1}: $expected');
        exitCode = 1;
    }
  }
  stdout.write(out);
}
