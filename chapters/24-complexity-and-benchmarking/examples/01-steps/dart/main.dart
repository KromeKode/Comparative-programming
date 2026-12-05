// Counts the steps that four algorithms take on n numbers, for each n on a line of its
// input: comparisons, which don't depend on the machine or the language. The numbers are
// the same in every language, from the Park-Miller generator, and each row says how much
// each count grew since the row before, which is how the growth shows: x2 for a linear
// algorithm when n doubles, and x4 for a quadratic one.
import 'dart:convert';
import 'dart:io';

// Insertion sort takes 2.5 billion comparisons at this size.
const maxN = 100000;

/// n numbers from the Park-Miller generator, seeded with 1: 1 to 2^31 - 2.
List<int> numbers(int n) {
  var state = 1;
  return [for (var i = 0; i < n; i++) state = state * 48271 % 2147483647];
}

int linearSearch(List<int> a, int target) {
  var steps = 0;
  for (final x in a) {
    steps++;
    if (x == target) break;
  }
  return steps;
}

/// a must be sorted. Finds where target would go, halving the range each step.
int binarySearch(List<int> a, int target) {
  var steps = 0;
  var (lo, hi) = (0, a.length);
  while (lo < hi) {
    final mid = (lo + hi) ~/ 2;
    steps++;
    if (a[mid] < target) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return steps;
}

/// Sorts a in place. Each number moves left past every larger one before it.
int insertionSort(List<int> a) {
  var steps = 0;
  for (var i = 1; i < a.length; i++) {
    final key = a[i];
    var j = i;
    while (j > 0) {
      steps++;
      if (a[j - 1] <= key) break;
      a[j] = a[j - 1];
      j--;
    }
    a[j] = key;
  }
  return steps;
}

/// Sorts a in place: sorts each half, then merges the halves.
int mergeSort(List<int> a) {
  if (a.length < 2) return 0;
  final mid = a.length ~/ 2;
  final left = a.sublist(0, mid), right = a.sublist(mid);
  var steps = mergeSort(left) + mergeSort(right);
  var (i, j) = (0, 0);
  while (i < left.length && j < right.length) {
    steps++;
    if (left[i] <= right[j]) {
      a[i + j] = left[i++];
    } else {
      a[i + j] = right[j++];
    }
  }
  while (i < left.length) {
    a[i + j] = left[i++];
  }
  while (j < right.length) {
    a[i + j] = right[j++];
  }
  return steps;
}

/// now / before, to two decimal places, rounded half up in whole numbers, so that every
/// language prints the same: 9 / 8 is 1.13, where a double would give 1.12.
String ratio(int now, int before) {
  final hundredths = (200 * now + before) ~/ (2 * before);
  final cents = '${hundredths % 100}'.padLeft(2, '0');
  return 'x${hundredths ~/ 100}.$cents';
}

final digits = RegExp(r'^[0-9]+$');

Future<void> main() async {
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') {
    lines.removeLast(); // the input ended with a newline, or was empty
  }
  List<int>? previous;
  var status = 0;
  const names = ['linear', 'binary', 'insertion', 'merge'];
  for (final (index, text) in lines.indexed) {
    final line = text.endsWith('\r')
        ? text.substring(0, text.length - 1)
        : text;
    if (line.isEmpty) continue;
    // Not int.parse(line), which takes " 12" and "+5". The length check keeps a long run
    // of digits from overflowing.
    final n = digits.hasMatch(line) && line.length <= 6 ? int.parse(line) : 0;
    if (n < 2 || n > maxN) {
      stderr.writeln('steps: line ${index + 1}: not a size from 2 to $maxN');
      status = 1;
      continue;
    }
    final a = numbers(n);
    final ordered = [...a]..sort();
    final counts = [
      linearSearch(a, 0), // 0 is never one of the numbers
      binarySearch(ordered, 1 << 31), // larger than them all
      insertionSort([...a]),
      mergeSort([...a]),
    ];
    final parts = [
      for (final (i, count) in counts.indexed)
        previous == null
            ? '${names[i]} $count'
            : '${names[i]} $count (${ratio(count, previous[i])})',
    ];
    print('n=$n: ${parts.join(', ')}');
    previous = counts;
  }
  exitCode = status;
}
