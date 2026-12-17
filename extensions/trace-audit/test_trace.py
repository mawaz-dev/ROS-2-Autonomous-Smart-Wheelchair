"""Black-box tests for the compiled offline C++ tool."""
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

BIN = pathlib.Path(sys.argv.pop(1)).resolve()


class TraceTests(unittest.TestCase):
    def run_data(self, text):
        with tempfile.TemporaryDirectory() as directory:
            file = pathlib.Path(directory) / "trace.csv"
            file.write_text(text)
            return subprocess.run([str(BIN), str(file)], text=True, capture_output=True)

    def test_known_geometry(self):
        result = self.run_data("time_s,x_m,y_m\n0,0,0\n2,3,4\n4,3,4\n6,6,8\n")
        self.assertEqual(result.returncode, 0)
        data = json.loads(result.stdout)
        self.assertEqual(data["samples"], 4)
        self.assertEqual(data["stationary_segments"], 1)
        self.assertEqual(data["path_length_m"], 10)
        self.assertEqual(data["elapsed_s"], 6)
        self.assertEqual(data["peak_segment_speed_m_s"], 2.5)
        self.assertAlmostEqual(data["mean_speed_m_s"], 10/6)

    def test_negative_coordinates_and_offset(self):
        result = self.run_data("time_s,x_m,y_m\n5,-1,-2\n9,-4,-6\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(json.loads(result.stdout)["path_length_m"], 5)

    def test_equal_time_rejected(self):
        self.assertEqual(self.run_data("time_s,x_m,y_m\n0,0,0\n0,1,1\n").returncode, 2)

    def test_bad_numeric_rejected(self):
        for bad in ("nan", "inf", "1x", "1000001", ""):
            with self.subTest(bad=bad):
                self.assertEqual(self.run_data(f"time_s,x_m,y_m\n0,0,0\n1,{bad},0\n").returncode, 2)

    def test_shape_header_and_short_trace(self):
        for invalid in ("t,x,y\n0,0,0\n1,1,1\n", "time_s,x_m,y_m\n0,0,0\n",
                        "time_s,x_m,y_m\n0,0,0\n1,2,3,4\n"):
            self.assertEqual(self.run_data(invalid).returncode, 2)

if __name__ == "__main__":
    unittest.main()
