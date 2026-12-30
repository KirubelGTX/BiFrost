// RoomLayout.js
// The real room maps: Layout = Room 1 (22 spots, IDs R<row>C<column>), Layout2 = Room 2 (14 spots, IDs B2R<row>C<column>), each with grid place and shape.
// Row 1 is the top row, column 1 is the left column. Tall = vertical box, the rest are horizontal.
// Hardcoded in this one place only: the web page gets it from GET /spots.
const Layout = [
  { Id: "R1C1", Row: 1, Col: 1, Tall: false },
  { Id: "R1C4", Row: 1, Col: 4, Tall: false },
  { Id: "R1C6", Row: 1, Col: 6, Tall: true },
  { Id: "R2C1", Row: 2, Col: 1, Tall: false },
  { Id: "R2C2", Row: 2, Col: 2, Tall: false },
  { Id: "R2C3", Row: 2, Col: 3, Tall: false },
  { Id: "R2C4", Row: 2, Col: 4, Tall: false },
  { Id: "R2C5", Row: 2, Col: 5, Tall: false },
  { Id: "R3C1", Row: 3, Col: 1, Tall: false },
  { Id: "R3C2", Row: 3, Col: 2, Tall: false },
  { Id: "R3C3", Row: 3, Col: 3, Tall: false },
  { Id: "R3C4", Row: 3, Col: 4, Tall: false },
  { Id: "R3C6", Row: 3, Col: 6, Tall: true },
  { Id: "R4C1", Row: 4, Col: 1, Tall: false },
  { Id: "R4C2", Row: 4, Col: 2, Tall: false },
  { Id: "R4C3", Row: 4, Col: 3, Tall: false },
  { Id: "R4C4", Row: 4, Col: 4, Tall: false },
  { Id: "R4C6", Row: 4, Col: 6, Tall: true },
  { Id: "R5C2", Row: 5, Col: 2, Tall: false },
  { Id: "R5C3", Row: 5, Col: 3, Tall: false },
  { Id: "R5C4", Row: 5, Col: 4, Tall: false },
  { Id: "R5C6", Row: 5, Col: 6, Tall: true }
];

const Layout2 = [
  { Id: "B2R1C1", Row: 1, Col: 1, Tall: true },
  { Id: "B2R1C3", Row: 1, Col: 3, Tall: false, Span: 3 },
  { Id: "B2R2C1", Row: 2, Col: 1, Tall: true },
  { Id: "B2R2C3", Row: 2, Col: 3, Tall: true },
  { Id: "B2R2C4", Row: 2, Col: 4, Tall: true },
  { Id: "B2R2C5", Row: 2, Col: 5, Tall: true },
  { Id: "B2R3C1", Row: 3, Col: 1, Tall: true },
  { Id: "B2R3C3", Row: 3, Col: 3, Tall: true },
  { Id: "B2R3C4", Row: 3, Col: 4, Tall: true },
  { Id: "B2R3C5", Row: 3, Col: 5, Tall: true },
  { Id: "B2R4C1", Row: 4, Col: 1, Tall: true },
  { Id: "B2R4C3", Row: 4, Col: 3, Tall: true },
  { Id: "B2R4C4", Row: 4, Col: 4, Tall: true },
  { Id: "B2R4C5", Row: 4, Col: 5, Tall: true }
];

// IsSpot: true when the text is one of the 36 spot IDs of Room 1 and Room 2. Calls Layout.concat, some.
function IsSpot(Id) {
  return Layout.concat(Layout2).some(function (S) { return S.Id === Id; });
}

module.exports = { Layout, Layout2, IsSpot };