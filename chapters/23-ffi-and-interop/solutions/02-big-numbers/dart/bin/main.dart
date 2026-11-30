import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

final lib = DynamicLibrary.open(
  Platform.isMacOS ? 'libbig.dylib' : 'libbig.so',
);

final class Big extends Opaque {}

const bigOk = 0, bigSyntax = 1;

final bigParse = lib
    .lookupFunction<
      Int Function(Pointer<Uint8>, Size, Pointer<Pointer<Big>>, Pointer<Size>),
      int Function(Pointer<Uint8>, int, Pointer<Pointer<Big>>, Pointer<Size>)
    >('big_parse');
final bigFromU64 = lib
    .lookupFunction<Pointer<Big> Function(Uint64), Pointer<Big> Function(int)>(
      'big_from_u64',
    );
typedef BinaryC = Pointer<Big> Function(Pointer<Big>, Pointer<Big>);
final bigAdd = lib.lookupFunction<BinaryC, BinaryC>('big_add');
final bigMul = lib.lookupFunction<BinaryC, BinaryC>('big_mul');
final bigToString = lib
    .lookupFunction<
      Pointer<Utf8> Function(Pointer<Big>),
      Pointer<Utf8> Function(Pointer<Big>)
    >('big_to_string');
final bigFreeString = lib
    .lookupFunction<Void Function(Pointer<Utf8>), void Function(Pointer<Utf8>)>(
      'big_free_string',
    );
final bigFree = lib
    .lookupFunction<Void Function(Pointer<Big>), void Function(Pointer<Big>)>(
      'big_free',
    );
final bigLive = lib.lookupFunction<Size Function(), int Function()>('big_live');
final bigError = lib
    .lookupFunction<Pointer<Utf8> Function(Int), Pointer<Utf8> Function(int)>(
      'big_error',
    );

class ParseError implements Exception {
  final int offset;
  ParseError(this.offset);
}

// Owns a Big, which free gives back to C. A NativeFinalizer could free it when the
// BigNumber is garbage, but the collector may never run, so this frees it by hand.
class BigNumber {
  Pointer<Big> _big;

  BigNumber(this._big) {
    if (_big == nullptr) throw OutOfMemoryError();
  }

  factory BigNumber.parse(Uint8List text) => using((arena) {
    final copy = arena<Uint8>(text.isEmpty ? 1 : text.length);
    copy.asTypedList(text.length).setAll(0, text);
    final big = arena<Pointer<Big>>();
    final offset = arena<Size>();
    final code = bigParse(copy, text.length, big, offset);
    if (code == bigSyntax) throw ParseError(offset.value);
    if (code != bigOk) throw OutOfMemoryError();
    return BigNumber(big.value);
  });

  BigNumber operator +(BigNumber other) => BigNumber(bigAdd(_big, other._big));
  BigNumber operator *(BigNumber other) => BigNumber(bigMul(_big, other._big));

  @override
  String toString() {
    final text = bigToString(_big);
    if (text == nullptr) throw OutOfMemoryError();
    try {
      return text.toDartString();
    } finally {
      bigFreeString(text);
    }
  }

  void free() {
    bigFree(_big);
    _big = nullptr;
  }
}

Future<void> main() async {
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  final out = StringBuffer();
  var status = 0;
  var sum = BigNumber(bigFromU64(0));
  var product = BigNumber(bigFromU64(1));
  try {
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
      final BigNumber value;
      try {
        value = BigNumber.parse(line);
      } on ParseError catch (error) {
        final message = bigError(bigSyntax).toDartString();
        stderr.writeln(
          'bigsum: line $number, column ${error.offset + 1}: $message',
        );
        status = 1;
        continue;
      }
      // Each operation makes a new Big, so the old ones are freed once the new are.
      final newSum = sum + value, newProduct = product * value;
      sum.free();
      product.free();
      value.free();
      sum = newSum;
      product = newProduct;
    }
    out.writeln('sum: $sum');
    out.writeln('product: $product');
  } finally {
    sum.free();
    product.free();
  }
  out.writeln('live: ${bigLive()}');
  stdout.write(out);
  exitCode = status;
}
