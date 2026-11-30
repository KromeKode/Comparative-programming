// Reads whole numbers, one on each line, and prints them in order. It reads each number
// with C's strtol, and sorts them with C's qsort, so that every version of this program,
// in every language, calls the same two C functions. A line that strtol doesn't take
// whole, or whose number doesn't fit in a long, gets a message on stderr, and the exit
// status is then 1. Blank lines are skipped.
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

// Each C function has two types: its C type, made of dart:ffi's Long, Int, and Pointer,
// and the Dart type that calls it, made of int and Pointer.
typedef StrtolC = Long Function(Pointer<Char>, Pointer<Pointer<Char>>, Int);
typedef StrtolDart = int Function(Pointer<Char>, Pointer<Pointer<Char>>, int);
typedef CompareC = Int Function(Pointer<Long>, Pointer<Long>);
typedef QsortC =
    Void Function(Pointer<Void>, Size, Size, Pointer<NativeFunction<CompareC>>);
typedef QsortDart =
    void Function(Pointer<Void>, int, int, Pointer<NativeFunction<CompareC>>);
typedef ErrnoC = Pointer<Int> Function();

// The program itself, with the C library it's linked to.
final libc = DynamicLibrary.process();
final strtol = libc.lookupFunction<StrtolC, StrtolDart>('strtol');
final qsort = libc.lookupFunction<QsortC, QsortDart>('qsort');
// errno is a macro in C, for a variable of each thread's own, and C libraries give a
// function that returns its address. glibc's and Apple's have different names.
final errnoLocation = libc.lookupFunction<ErrnoC, ErrnoC>(
  Platform.isMacOS ? '__error' : '__errno_location',
);
const erange = 34; // the same on Linux and macOS

class ParseError implements Exception {
  final String message;
  ParseError(this.message);
}

// fromFunction needs a top-level or static function, and a value to return to C if it
// throws, since an exception can't go through C's frames.
int compareLongs(Pointer<Long> a, Pointer<Long> b) =>
    a.value.compareTo(b.value);
final compareLongsPointer = Pointer.fromFunction<CompareC>(compareLongs, 0);

int parse(List<int> line) {
  // using frees everything allocated from its arena when the function returns.
  return using((arena) {
    // C's memory, with a '\0' after the bytes. A '\0' in the line stops strtol early,
    // so the length that strtol used is checked against the line's.
    final text = arena<Uint8>(line.length + 1);
    text.asTypedList(line.length + 1)
      ..setAll(0, line)
      ..[line.length] = 0;
    final end = arena<Pointer<Char>>();
    // The VM promises nothing about errno between two calls, since it may call C itself
    // in between. In practice, nothing runs between these.
    errnoLocation().value = 0;
    final value = strtol(text.cast(), end, 10);
    final errno = errnoLocation().value;
    final used = end.value.address - text.address;
    if (used == 0 || used != line.length)
      throw ParseError('not a whole number');
    if (errno == erange) throw ParseError('out of range');
    return value;
  });
}

Future<void> main() async {
  final numbers = <int>[];
  var status = 0;
  // Bytes, not text, since a C string is bytes.
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  var number = 0;
  for (var start = 0; start < bytes.length;) {
    var end = bytes.indexOf(0x0a, start);
    if (end == -1) end = bytes.length;
    number++;
    var line = Uint8List.sublistView(bytes, start, end);
    start = end + 1;
    if (line.isNotEmpty && line.last == 0x0d) {
      line = Uint8List.sublistView(line, 0, line.length - 1);
    }
    if (line.isEmpty) continue;
    try {
      numbers.add(parse(line));
    } on ParseError catch (problem) {
      stderr.writeln('sortnums: line $number: ${problem.message}');
      status = 1;
    }
  }
  // An array of C longs, in C's memory, which qsort sorts in place.
  final array = calloc<Long>(numbers.length);
  for (var i = 0; i < numbers.length; i++) {
    array[i] = numbers[i];
  }
  qsort(array.cast(), numbers.length, sizeOf<Long>(), compareLongsPointer);
  final out = StringBuffer();
  for (var i = 0; i < numbers.length; i++) {
    out.writeln(array[i]);
  }
  calloc.free(array);
  stdout.write(out);
  exitCode = status;
}
