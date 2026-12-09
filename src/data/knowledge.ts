export type KnowledgeKind = 'page' | 'passage' | 'symbol' | 'source' | 'workflow';
export type EvidenceKind = 'heading' | 'prose' | 'code' | 'authored-link';

export interface KnowledgeNode {
  id: string;
  kind: KnowledgeKind;
  label: string;
  text?: string;
  description?: string;
  version?: string;
  compatibility?: '0.5' | 'nightly';
  lesson?: { href: string; title: string; series: string; position: number; total: number };
  format?: 'heading' | 'prose' | 'code';
  href?: string;
  page?: string;
}

export interface KnowledgeEdge {
  source: string;
  target: string;
  kind: 'contains' | 'reference' | 'source' | 'workflow' | 'link';
  evidence: EvidenceKind[];
}

export interface KnowledgeIndex {
  nodes: KnowledgeNode[];
  edges: KnowledgeEdge[];
}

export type KnowledgeNeighbor = { node: KnowledgeNode; edge: KnowledgeEdge };

export function indexKnowledgeGraph(index: KnowledgeIndex) {
  const nodes = new Map(index.nodes.map((node) => [node.id, node]));
  const neighbors = new Map<string, KnowledgeNeighbor[]>();
  function add(id: string, neighbor: KnowledgeNeighbor) {
    const list = neighbors.get(id) ?? [];
    list.push(neighbor);
    neighbors.set(id, list);
  }
  for (const edge of index.edges) {
    const source = nodes.get(edge.source);
    const target = nodes.get(edge.target);
    if (!source || !target) continue;
    add(source.id, { node: target, edge });
    add(target.id, { node: source, edge });
  }
  return { nodes, neighbors };
}
