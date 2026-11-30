import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

// struct tm, as glibc and macOS lay it out: nine ints, then two fields that POSIX
// doesn't name but both have. gmtime_r writes all of it, so it must all be here.
final class Tm extends Struct {
  @Int()
  external int tmSec,
      tmMin,
      tmHour,
      tmMday,
      tmMon,
      tmYear,
      tmWday,
      tmYday,
      tmIsdst;
  @Long()
  external int tmGmtoff;
  external Pointer<Char> tmZone;
}

final libc = DynamicLibrary.process();
// time_t is 64 bits on 64-bit Linux and macOS.
final gmtimeR = libc
    .lookupFunction<
      Pointer<Tm> Function(Pointer<Int64>, Pointer<Tm>),
      Pointer<Tm> Function(Pointer<Int64>, Pointer<Tm>)
    >('gmtime_r');
final strftime = libc
    .lookupFunction<
      Size Function(Pointer<Uint8>, Size, Pointer<Uint8>, Pointer<Tm>),
      int Function(Pointer<Uint8>, int, Pointer<Uint8>, Pointer<Tm>)
    >('strftime');

class Problem implements Exception {
  final String message;
  Problem(this.message);
}

final number = RegExp(r'^-?[0-9]+$');

Uint8List formatTime(Uint8List line) {
  final space = line.indexOf(0x20);
  final text = space == -1 ? '' : String.fromCharCodes(line, 0, space);
  // tryParse gives null for a number that doesn't fit in 64 bits.
  final seconds = number.hasMatch(text) ? int.tryParse(text) : null;
  if (seconds == null) throw Problem('expected SECONDS FORMAT');
  return using((arena) {
    final time = arena<Int64>()..value = seconds;
    final tm = arena<Tm>();
    if (gmtimeR(time, tm) == nullptr) throw Problem('out of range');
    // strftime returns 0 both when the result doesn't fit and when it's empty, so the
    // format gets an "x" in front, which makes it never empty, and the result loses it.
    final format = Uint8List.sublistView(line, space + 1);
    final marked = arena<Uint8>(format.length + 2);
    marked.asTypedList(format.length + 2)
      ..[0] = 0x78
      ..setAll(1, format)
      ..[format.length + 1] = 0;
    for (var size = 64; ; size *= 2) {
      final buffer = arena<Uint8>(size);
      final n = strftime(buffer, size, marked, tm);
      if (n > 0) return Uint8List.fromList(buffer.asTypedList(n).sublist(1));
    }
  });
}

Future<void> main() async {
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  final output = BytesBuilder(copy: false);
  var status = 0;
  var lineNumber = 0;
  for (var start = 0; start < bytes.length;) {
    var end = bytes.indexOf(0x0a, start);
    if (end == -1) end = bytes.length;
    lineNumber++;
    var line = Uint8List.sublistView(bytes, start, end);
    start = end + 1;
    if (line.isNotEmpty && line.last == 0x0d) {
      line = Uint8List.sublistView(line, 0, line.length - 1);
    }
    if (line.isEmpty) continue;
    try {
      output
        ..add(formatTime(line))
        ..addByte(0x0a);
    } on Problem catch (problem) {
      stderr.writeln('utctime: line $lineNumber: ${problem.message}');
      status = 1;
    }
  }
  stdout.add(output.takeBytes());
  exitCode = status;
}
