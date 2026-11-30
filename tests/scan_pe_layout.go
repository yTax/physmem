// Gate: ytaxinfra/delivery.ScanPEWatermarkLayout must find the three masked
// watermark slots and eight chaff slots outside executable sections.
package main

import (
	"fmt"
	"os"

	"github.com/yTax/ytaxinfra/delivery"
)

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintln(os.Stderr, "usage: scan_pe_layout <image>")
		os.Exit(2)
	}
	data, err := os.ReadFile(os.Args[1])
	if err != nil {
		fmt.Fprintln(os.Stderr, "read:", err)
		os.Exit(1)
	}
	layout, err := delivery.ScanPEWatermarkLayout(data, 3, 48, 8, 64)
	if err != nil {
		fmt.Fprintln(os.Stderr, "ScanPEWatermarkLayout:", err)
		os.Exit(1)
	}
	if len(layout.Watermarks) != 3 || len(layout.Chaff) != 8 {
		fmt.Fprintf(os.Stderr, "slots: watermarks=%d chaff=%d\n", len(layout.Watermarks), len(layout.Chaff))
		os.Exit(1)
	}
	fmt.Printf("SCANPE WATERMARK PASS watermarks=%d chaff=%d\n", len(layout.Watermarks), len(layout.Chaff))
}
