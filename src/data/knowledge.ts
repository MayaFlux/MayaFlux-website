export type KnowledgeKind = 'page' | 'passage' | 'symbol' | 'source' | 'workflow';
export type EvidenceKind = 'heading' | 'prose' | 'code' | 'authored-link';

export interface KnowledgeNode {
  id: string;
  kind: KnowledgeKind;
  label: string;
  text?: string;
  description?: string;
  version?: string;
  compatibility?: '0.5' | '0.6' | 'nightly';
  lesson?: { href: string; title: string; series: string; position: number; total: number };
  example?: {
    href: string;
    title: string;
    programHref: string;
    programKind: 'complete' | 'patch';
    recordings: { href: string; label: string }[];
  };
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

export const knowledgeFragment = (id: string) => '#node=' + encodeURIComponent(id);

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

export function knowledgeConnections(graph: ReturnType<typeof indexKnowledgeGraph>, focus: KnowledgeNode) {
  const direct = graph.neighbors.get(focus.id) ?? [];
  if (focus.kind !== 'page') return direct;

  return direct.flatMap(({ node, edge }) => {
    if (edge.kind === 'contains') {
      const outgoing = graph.neighbors.get(node.id) ?? [];
      return [{ node, edge }, ...outgoing.filter((connection) => connection.edge.kind !== 'contains')];
    }
    const article = node.page && graph.nodes.get(node.page);
    return [{ node: article || node, edge }];
  });
}

export function filterKnowledgeConnections(
  connections: KnowledgeNeighbor[],
  relationship: KnowledgeEdge['kind'] | 'all' | 'references',
  evidence: EvidenceKind | 'all',
) {
  return connections.filter(({ edge }) =>
    (relationship === 'all' || (relationship === 'references' ? edge.kind !== 'contains' : edge.kind === relationship)) &&
    (evidence === 'all' || edge.evidence.includes(evidence)));
}
