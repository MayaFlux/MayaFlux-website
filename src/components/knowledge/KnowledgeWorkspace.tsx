import { useEffect, useMemo, useRef, useState } from 'react';
import { Background, Controls, MiniMap, Position, ReactFlow, useNodesState, type Edge, type Node } from '@xyflow/react';
import {
  filterKnowledgeConnections, indexKnowledgeGraph, knowledgeConnections, knowledgeFragment as fragment,
  type EvidenceKind, type KnowledgeEdge, type KnowledgeIndex,
  type KnowledgeNeighbor, type KnowledgeNode,
} from '../../data/knowledge';

const kinds = {
  page: 'Article', passage: 'Passage', symbol: 'API reference',
  source: 'Repository source', workflow: 'Workflow',
};
const relationships = {
  contains: 'Article passage', reference: 'API reference', source: 'Repository link',
  workflow: 'Workflow mention', link: 'Article link',
};
const evidenceLabels: Record<EvidenceKind, string> = {
  code: 'Code example',
  prose: 'Prose mention',
  heading: 'Heading',
  'authored-link': 'Authored link',
};
const initialFocus = 'workflow:time-maps';
const graphLimit = 12;
const resultLimit = 24;
const nodeWidth = 172;
const nodeHeight = 64;
const nodeDimensions: Pick<Node, 'width' | 'height' | 'handles'> = {
  width: nodeWidth,
  height: nodeHeight,
  handles: [
    { type: 'target', position: Position.Top, x: nodeWidth / 2, y: 0, width: 0, height: 0 },
    { type: 'source', position: Position.Bottom, x: nodeWidth / 2, y: nodeHeight, width: 0, height: 0 },
  ],
};

const requestedFocus = () => new URLSearchParams(location.hash.slice(1)).get('node') ?? initialFocus;
const edgeId = ({ source, target, kind }: KnowledgeEdge) => JSON.stringify([source, target, kind]);
type RelationshipFilter = Parameters<typeof filterKnowledgeConnections>[1];

function shortText(text: string, length: number) {
  return text.length > length ? text.slice(0, length).trimEnd() + '…' : text;
}

function graphLabel(node: KnowledgeNode) {
  if (node.kind === 'passage') return shortText((node.text ?? node.label).replace(/\s+/g, ' '), 64);
  return shortText(node.label, 64);
}

function NearbyGraph({ focus, visible, selected, highlighted, onHighlight, onFocus, onInspect }: {
  focus: KnowledgeNode;
  visible: KnowledgeNeighbor[];
  selected?: string;
  highlighted?: string;
  onHighlight: (id?: string) => void;
  onFocus: (id: string, keyboard?: boolean) => void;
  onInspect: (id: string) => void;
}) {
  const activeNeighbor = visible.some(({ node }) => node.id === highlighted) ? highlighted : undefined;
  const graphNodes: Node[] = [{
    ...nodeDimensions,
    id: focus.id,
    data: { label: graphLabel(focus) },
    position: { x: 0, y: 0 },
    className: 'workspace-focus-node',
  }, ...visible.map(({ node }, index) => {
    const angle = index * 2 * Math.PI / visible.length - Math.PI / 2;
    return {
      ...nodeDimensions,
      id: node.id,
      data: { label: graphLabel(node) },
      position: { x: 450 * Math.cos(angle), y: 265 * Math.sin(angle) },
      className: 'workspace-node-' + node.kind,
    };
  })];
  const edges: Edge[] = visible.map(({ edge, node }) => {
    const incoming = edge.target === focus.id;
    return {
      id: node.id,
      source: incoming ? node.id : focus.id,
      target: incoming ? focus.id : node.id,
      selected: selected === node.id,
      className: activeNeighbor ? node.id === activeNeighbor ? 'workspace-highlighted' : 'workspace-muted' : undefined,
      ariaLabel: `Show evidence for ${relationships[edge.kind].toLowerCase()} connecting ${graphLabel(focus)} and ${graphLabel(node)}`,
      domAttributes: {
        onKeyDown: (event) => {
          if (event.key !== 'Enter' && event.key !== ' ') return;
          event.preventDefault();
          onInspect(edgeId(edge));
        },
      },
    };
  });
  const [nodes, , onNodesChange] = useNodesState(graphNodes);
  const graphElement = (element: EventTarget | null) => element instanceof Element
    ? element.closest<HTMLElement>('.react-flow__node, .react-flow__edge') : null;

  return (
    <div className="workspace-graph" role="region" aria-label="Selected item and nearby connections"
      data-highlighted={highlighted}
      onFocus={(event) => onHighlight(graphElement(event.target)?.dataset.id)}
      onBlur={(event) => onHighlight(graphElement(event.relatedTarget)?.dataset.id)}
      onKeyDown={(event) => {
        const node = graphElement(event.target);
        if (event.key !== 'Enter' || !node?.classList.contains('react-flow__node') || !node.dataset.id) return;
        event.preventDefault();
        onFocus(node.dataset.id, true);
      }}>
      <ReactFlow
        nodes={activeNeighbor ? nodes.map((node) => ({
          ...node,
          className: `${node.className} ${node.id === focus.id || node.id === activeNeighbor ? 'workspace-highlighted' : 'workspace-muted'}`,
        })) : nodes}
        edges={edges}
        onNodesChange={onNodesChange}
        onNodeClick={(_, node) => onFocus(node.id)}
        onNodeMouseEnter={(_, node) => onHighlight(node.id)}
        onNodeMouseLeave={() => onHighlight()}
        onEdgeClick={(_, edge) => {
          const connection = visible.find(({ node }) => node.id === edge.id);
          if (connection) onInspect(edgeId(connection.edge));
        }}
        onEdgeMouseEnter={(_, edge) => onHighlight(edge.id)}
        onEdgeMouseLeave={() => onHighlight()}
        nodesConnectable={false}
        deleteKeyCode={null}
        fitView
        minZoom={0.25}
        maxZoom={2}
      >
        <Background />
        <Controls showInteractive={false} />
        <MiniMap position="bottom-right" pannable zoomable />
      </ReactFlow>
    </div>
  );
}

function Connections({ focus, related, nodes, onFocus }: {
  focus: KnowledgeNode;
  related: KnowledgeNeighbor[];
  nodes: Map<string, KnowledgeNode>;
  onFocus: (id: string, keyboard?: boolean) => void;
}) {
  const [selected, setSelected] = useState<string>();
  const [relationship, setRelationship] = useState<RelationshipFilter>(focus.kind === 'page' ? 'references' : 'all');
  const [evidence, setEvidence] = useState<EvidenceKind | 'all'>('all');
  const [highlighted, setHighlighted] = useState<string>();
  const evidenceHeading = useRef<HTMLHeadingElement>(null);
  const filtered = filterKnowledgeConnections(related, relationship, evidence);
  const nearest = new Map<string, KnowledgeNeighbor>();
  for (const item of filtered) {
    if (!nearest.has(item.node.id) || edgeId(item.edge) === selected) nearest.set(item.node.id, item);
  }
  const visible = [...nearest.values()].slice(0, graphLimit);
  const connection = selected ? filtered.find(({ edge }) => edgeId(edge) === selected) : undefined;
  const passage = connection && nodes.get(connection.edge.kind === 'contains' ? connection.edge.target : connection.edge.source);
  const article = passage?.page ? nodes.get(passage.page) : undefined;
  const visibleKinds = new Set(related.map(({ edge }) => edge.kind));
  const visibleEvidence = new Set(related.flatMap(({ edge }) => edge.evidence));

  function inspect(id: string) {
    setSelected(id);
    evidenceHeading.current?.focus();
  }

  return (
    <>
      <div className="workspace-filters">
        <label>Connection
          <select value={relationship} onChange={(event) => {
            setRelationship(event.currentTarget.value as RelationshipFilter);
            setHighlighted(undefined);
          }}>
            {focus.kind === 'page' && <option value="references">Article references</option>}
            <option value="all">All connections</option>
            {Object.entries(relationships).filter(([kind]) => visibleKinds.has(kind as KnowledgeEdge['kind']))
              .map(([kind, label]) => <option key={kind} value={kind}>{label}</option>)}
          </select>
        </label>
        <label>Evidence type
          <select value={evidence} onChange={(event) => {
            setEvidence(event.currentTarget.value as EvidenceKind | 'all');
            setHighlighted(undefined);
          }}>
            <option value="all">All evidence</option>
            {Object.entries(evidenceLabels).filter(([kind]) => visibleEvidence.has(kind as EvidenceKind))
              .map(([kind, label]) => <option key={kind} value={kind}>{label}</option>)}
          </select>
        </label>
      </div>
      <p className="workspace-meta" role="status">
        {filtered.length} {filtered.length === 1 ? 'connection' : 'connections'}
        {nearest.size > graphLimit && ` · ${graphLimit} of ${nearest.size} related items shown in graph`}
      </p>
      {visible.length > 0 && <NearbyGraph key={relationship + ':' + evidence} focus={focus} visible={visible}
        selected={connection?.node.id} highlighted={highlighted} onHighlight={setHighlighted}
        onFocus={onFocus} onInspect={inspect} />}
      <section id="workspace-evidence" className="workspace-evidence" aria-labelledby="workspace-evidence-title">
        <h3 id="workspace-evidence-title" ref={evidenceHeading} tabIndex={-1}>Connection evidence</h3>
        {connection && passage ? (
          <>
            <p className="workspace-meta">{relationships[connection.edge.kind]} · {connection.edge.evidence.map((kind) => evidenceLabels[kind]).join(' · ')}</p>
            <p>{[article?.label, passage.label !== article?.label ? passage.label : undefined].filter(Boolean).join(' › ')}</p>
            {passage.format === 'code' ? <pre><code>{passage.text}</code></pre> : <blockquote>{passage.text}</blockquote>}
            <ul className="workspace-evidence-links">
              {passage.href && <li><a href={passage.href}>Read source passage</a></li>}
              {passage.format === 'code' && <li><a href={'/knowledge/' + fragment(passage.id)}>Open highlighted code preview</a></li>}
            </ul>
          </>
        ) : <p>{filtered.length ? 'Select a graph line or use a connection’s Evidence button.' :
          related.length ? 'No connections match these filters.' : 'This item has no indexed connections.'}</p>}
      </section>
      {filtered.length > 0 && <>
        <h3>Connections</h3>
        <ul className="workspace-list">
          {filtered.map(({ node, edge }) => {
            const id = edgeId(edge);
            const source = nodes.get(edge.source);
            const relation = focus.kind === 'page' && edge.kind === 'link' && edge.target === focus.id
              ? 'Link to this article' : relationships[edge.kind];
            return (
              <li key={id} className="workspace-connection" data-neighbor={node.id}
                data-highlighted={highlighted === node.id || undefined}
                onMouseEnter={() => setHighlighted(node.id)} onMouseLeave={() => setHighlighted(undefined)}
                onFocus={() => setHighlighted(node.id)} onBlur={(event) => {
                  if (!event.currentTarget.contains(event.relatedTarget)) setHighlighted(undefined);
                }}>
                <div>
                  <a href={fragment(node.id)}>{node.label}</a>
                  <small>{relation}{focus.kind === 'page' && source?.kind === 'passage' ? ` · ${source.label}` : ''}</small>
                  {node.text && <p>{shortText(node.text.replace(/\s+/g, ' '), 220)}</p>}
                </div>
                <button type="button" aria-controls="workspace-evidence" aria-pressed={selected === id}
                  aria-label={`Evidence for ${relation.toLowerCase()} connecting to ${graphLabel(node)}${source?.kind === 'passage' ? ` in ${source.label}` : ''}`}
                  onClick={() => inspect(id)}>Evidence</button>
              </li>
            );
          })}
        </ul>
      </>}
    </>
  );
}

export default function KnowledgeWorkspace() {
  const [index, setIndex] = useState<KnowledgeIndex>();
  const [loadError, setLoadError] = useState(false);
  const [id, setId] = useState(initialFocus);
  const [query, setQuery] = useState('');
  const selectionHeading = useRef<HTMLHeadingElement>(null);
  const keyboardDestination = useRef<string | undefined>(undefined);

  useEffect(() => {
    setId(requestedFocus());
    const updateFocus = () => setId(requestedFocus());
    window.addEventListener('hashchange', updateFocus);
    const controller = new AbortController();
    fetch('/knowledge/index.json', { signal: controller.signal })
      .then(async (response) => {
        if (!response.ok) throw new Error('Index unavailable');
        setIndex(await response.json() as KnowledgeIndex);
      })
      .catch(() => {
        if (!controller.signal.aborted) setLoadError(true);
      });
    return () => {
      controller.abort();
      window.removeEventListener('hashchange', updateFocus);
    };
  }, []);

  const graph = useMemo(() => index && indexKnowledgeGraph(index), [index]);
  const searchable = useMemo(() => index ? index.nodes.map((node) => ({
    node,
    name: node.label.toLowerCase(),
    text: [node.text, node.description, node.lesson?.series, node.lesson?.title].filter(Boolean).join(' ').toLowerCase(),
  })) : [], [index]);
  const terms = query.toLowerCase().match(/[\p{L}\p{N}_:]+/gu) ?? [];
  const matches = terms.length ? searchable.flatMap(({ node, name, text }) => {
    const scores = terms.map((term) => Number(name.includes(term)) * (node.kind === 'passage' ? 2 : 8) + Number(text.includes(term)) * 4);
    return scores.every(Boolean) ? [{ node, score: scores.reduce((sum, score) => sum + score, 0) }] : [];
  }).sort((left, right) => right.score - left.score).map(({ node }) => node) :
    (index?.nodes ?? []).filter(({ kind }) => kind === 'workflow');
  const focus = graph?.nodes.get(id) ?? graph?.nodes.get(initialFocus);
  const related = useMemo(() => graph && focus ? knowledgeConnections(graph, focus) : [], [graph, focus]);
  useEffect(() => {
    if (!focus || keyboardDestination.current !== focus.id) return;
    keyboardDestination.current = undefined;
    selectionHeading.current?.focus();
  }, [focus]);

  function navigate(target: string, keyboard = false) {
    if (target === focus?.id) return;
    if (keyboard) keyboardDestination.current = target;
    location.hash = fragment(target);
  }

  return (
    <section data-knowledge-workspace>
      <div className="workspace-search">
        <label htmlFor="workspace-query">Find an article, workflow, or API</label>
        <input id="workspace-query" type="search" value={query} disabled={!graph}
          onChange={(event) => setQuery(event.currentTarget.value)} />
      </div>
      {!graph ? <p role="status">{loadError ? 'The knowledge index could not be loaded.' : 'Loading the knowledge index…'}</p> : (
        <div className="workspace-columns">
          <section aria-label={terms.length ? 'Search results' : 'Workflows'}>
            <h2>{terms.length ? 'Search results' : 'Workflows'}</h2>
            {terms.length > 0 && <p className="workspace-meta" role="status">{matches.length} results</p>}
            <ul className="workspace-list">
              {matches.slice(0, resultLimit).map((node) => (
                <li key={node.id}>
                  <a href={fragment(node.id)} aria-current={node.id === focus?.id ? 'true' : undefined}>{node.label}</a>
                  <small>{kinds[node.kind]}</small>
                  {node.text && <p>{shortText(node.text, 140)}</p>}
                </li>
              ))}
            </ul>
          </section>
          {focus && (
            <section aria-labelledby="workspace-selection">
              <p className="workspace-meta">{kinds[focus.kind]}</p>
              <h2 id="workspace-selection" ref={selectionHeading} tabIndex={-1}>{focus.label}</h2>
              {focus.lesson && <p className="workspace-meta">{focus.lesson.series} · Lesson {focus.lesson.position} of {focus.lesson.total}</p>}
              {focus.compatibility === 'nightly' && <p className="workspace-meta">Requires MayaFlux nightly</p>}
              {(focus.text || focus.description) && <p>{focus.text ?? focus.description}</p>}
              {focus.href && <a href={focus.href}>{focus.kind === 'passage' ? 'Read this passage' : 'Open source'}</a>}
              {focus.format === 'code' && <p><a href={'/knowledge/' + fragment(focus.id)}>Open highlighted code preview</a></p>}
              <Connections key={focus.id} focus={focus} related={related} nodes={graph.nodes} onFocus={navigate} />
            </section>
          )}
        </div>
      )}
    </section>
  );
}
