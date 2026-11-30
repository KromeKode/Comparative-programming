// Counts the words in its input, with the C library tally, and prints how many there
// were, how many were different, and the ten most common, with how often each came.
// tally reads UTF-8, and a line that isn't gets a message on stderr, isn't counted, and
// makes the exit status 1.
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

// dlopen, which open calls, looks for a bare file name in the folders that
// LD_LIBRARY_PATH lists (DYLD_LIBRARY_PATH on macOS), and then in the system's.
final lib = DynamicLibrary.open(
  Platform.isMacOS ? 'libtally.dylib' : 'libtally.so',
);

// An opaque type: Dart only ever holds pointers to it.
final class Tally extends Opaque {}

// A struct, laid out as C lays it out, with the same padding. The annotations give the
// C types of fields that Dart sees as int.
final class TallyEntry extends Struct {
  external Pointer<Utf8> word;
  @Uint32()
  external int length;
  @Uint64()
  external int count;
}

const tallyOk = 0, tallyNoMemory = 2;

// The declarations from tally.h, each with its C type and its Dart type.
final tallyNew = lib
    .lookupFunction<Pointer<Tally> Function(), Pointer<Tally> Function()>(
      'tally_new',
    );
final tallyAdd = lib
    .lookupFunction<
      Int Function(Pointer<Tally>, Pointer<Uint8>, Size, Pointer<Size>),
      int Function(Pointer<Tally>, Pointer<Uint8>, int, Pointer<Size>)
    >('tally_add');
final tallyTotal = lib
    .lookupFunction<
      Uint64 Function(Pointer<Tally>),
      int Function(Pointer<Tally>)
    >('tally_total');
final tallyDistinct = lib
    .lookupFunction<
      Size Function(Pointer<Tally>),
      int Function(Pointer<Tally>)
    >('tally_distinct');
final tallyTop = lib
    .lookupFunction<
      Size Function(Pointer<Tally>, Pointer<TallyEntry>, Size),
      int Function(Pointer<Tally>, Pointer<TallyEntry>, int)
    >('tally_top');
final tallyError = lib
    .lookupFunction<Pointer<Utf8> Function(Int), Pointer<Utf8> Function(int)>(
      'tally_error',
    );
// tally_free as a C function pointer, which the finalizer below calls from C, and as a
// Dart function.
final tallyFreePointer = lib
    .lookup<NativeFunction<Void Function(Pointer<Tally>)>>('tally_free');
final tallyFree = tallyFreePointer.asFunction<void Function(Pointer<Tally>)>();

class TallyError implements Exception {
  final String message;
  final int offset;
  TallyError(int code, this.offset) : message = tallyError(code).toDartString();
}

// Owns a C Tally, and frees it in close. In case close is never called, a NativeFinalizer
// frees it when the WordCount is garbage, and close detaches it so that it can't free
// the Tally twice. Finalizable keeps the WordCount alive until each method that uses
// the pointer has returned.
class WordCount implements Finalizable {
  static final _finalizer = NativeFinalizer(tallyFreePointer.cast());
  Pointer<Tally> _tally;

  WordCount() : _tally = tallyNew() {
    if (_tally == nullptr) throw OutOfMemoryError();
    _finalizer.attach(this, _tally.cast(), detach: this);
  }

  void close() {
    _finalizer.detach(this);
    tallyFree(_tally);
    _tally = nullptr;
  }

  void add(Uint8List text) {
    // Dart's memory can move, so the bytes are copied into C's memory for the call.
    using((arena) {
      final copy = arena<Uint8>(text.length);
      copy.asTypedList(text.length).setAll(0, text);
      final offset = arena<Size>();
      final code = tallyAdd(_tally, copy, text.length, offset);
      if (code == tallyNoMemory) throw OutOfMemoryError();
      if (code != tallyOk) throw TallyError(code, offset.value);
    });
  }

  int get total => tallyTotal(_tally);
  int get distinct => tallyDistinct(_tally);

  // The words are copied into Dart strings, so they outlive the Tally.
  List<(String, int)> top(int capacity) => using((arena) {
    final entries = arena<TallyEntry>(capacity);
    final n = tallyTop(_tally, entries, capacity);
    return [
      for (var i = 0; i < n; i++)
        (
          entries[i].word.toDartString(length: entries[i].length),
          entries[i].count,
        ),
    ];
  });
}

Future<void> main() async {
  var status = 0;
  // Bytes, since tally checks the UTF-8 itself.
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  final words = WordCount();
  try {
    var number = 0;
    for (var start = 0; start < bytes.length;) {
      var end = bytes.indexOf(0x0a, start);
      if (end == -1) end = bytes.length;
      number++;
      try {
        words.add(Uint8List.sublistView(bytes, start, end));
      } on TallyError catch (error) {
        stderr.writeln(
          'tally: line $number, byte ${error.offset + 1}: ${error.message}',
        );
        status = 1;
      }
      start = end + 1;
    }
    final out = StringBuffer(
      'words: ${words.total}, different: ${words.distinct}\n',
    );
    for (final (word, count) in words.top(10)) {
      out.writeln('$count $word');
    }
    stdout.write(out);
  } finally {
    words.close();
  }
  exitCode = status;
}
