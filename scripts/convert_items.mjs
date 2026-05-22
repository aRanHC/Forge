// Converts 道具相關16.0.0.xlsx → data/items.json
// Usage: node scripts/convert_items.mjs
import { readFileSync, writeFileSync } from 'fs';
import XLSX from 'xlsx';

const wb = XLSX.readFile('道具相關16.0.0.xlsx');

// Sheet 1: itemtxt — ID, Name, Explain
const nameSheet = XLSX.utils.sheet_to_json(wb.Sheets['itemtxt'], { header: 1 });
// Build name lookup: rowIndex → name (skip header row)
const nameByIndex = {};
for (let i = 1; i < nameSheet.length; i++) {
  const row = nameSheet[i];
  if (row[1] && !row[1].startsWith('#Rejected#')) {
    nameByIndex[i - 1] = row[1]; // 0-indexed, offset by header
  }
}

// Sheet 2: ItemData — LookUp_Name, Dec_Id, HEX_Id, ID, 可携带过滤, 类型, Rare, 玩家Max, ...
const dataSheet = XLSX.utils.sheet_to_json(wb.Sheets['ItemData'], { header: 1 });
const header = dataSheet[0];
const colIdx = (name) => header.indexOf(name);

const items = [];
for (let i = 1; i < dataSheet.length; i++) {
  const row = dataSheet[i];
  const itemId = parseInt(row[colIdx('ID')], 10);
  if (!itemId) continue; // skip empty rows

  const category = row[colIdx('类型')] || 'Unknown';
  const rare = row[colIdx('Rare')] || 'Ra1';
  const maxCarry = parseInt(row[colIdx('玩家Max')], 10) || 0;
  const name = nameByIndex[i - 1] || `Item_${itemId}`;

  items.push({ id: itemId, name, category, rare, maxCarry });
}

// Sort by ID for consistent display
items.sort((a, b) => a.id - b.id);

writeFileSync('data/items.json', JSON.stringify(items, null, 2), 'utf-8');
console.log(`Converted ${items.length} items to data/items.json`);
